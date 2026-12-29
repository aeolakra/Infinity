#include "net/transfer_engine.hpp"

#include <pixelzero/foundation/platform/native_modules.hpp>

#include <algorithm>
#include <ctime>
#include <charconv>
#include <unordered_set>
#include <filesystem>
#include <fstream>
#include <random>
#ifndef _WIN32
#include <poll.h>
#endif
#include <sstream>

namespace fs = std::filesystem;

namespace infinity::net {

namespace {
bool read_size(const std::string& value, uint64_t& result) {
    const auto end = value.data() + value.size();
    const auto parsed = std::from_chars(value.data(), end, result);
    return parsed.ec == std::errc{} && parsed.ptr == end;
}

void interrupt_socket(SocketHandle fd) {
    if (fd == kInvalidSocket) return;
#ifdef _WIN32
    ::shutdown(fd, SD_BOTH);
#else
    ::shutdown(fd, SHUT_RDWR);
#endif
}

constexpr const char* kServiceTypePeer  = "_infinity._tcp.local.";
constexpr const char* kServiceTypeGroup = "_infinity-grp._tcp.local.";
constexpr size_t kChunkSize = 128 * 1024; // 128 KB low-footprint streaming buffer (<= 512 KB total across 4 streams)
} // namespace

TransferEngine::TransferEngine() {
    ensure_sockets_initialized();
    device_id_ = random_id();
    save_dir_ = pixelzero::native::FileSystem::downloads_dir();
}

TransferEngine::~TransferEngine() {
    shutdown();
}

void TransferEngine::shutdown() {
    // Clear UI callbacks FIRST so no listener can fire during teardown / static destruction!
    {
        std::lock_guard<std::mutex> lk(mu_);
        cbs_ = Callbacks{};
    }
    cancel_active_transfer();
    stop_discovery();
    stop_receiving();
    leave_group();
    if (send_thread_.joinable()) send_thread_.join();
}

void TransferEngine::set_callbacks(Callbacks cbs) {
    std::lock_guard<std::mutex> lk(mu_);
    cbs_ = std::move(cbs);
}

void TransferEngine::configure_identity(const std::string& device_id,
                                        const std::string& display_name,
                                        const std::string& os_name,
                                        uint32_t avatar_color) {
    bool republish = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!device_id.empty()) device_id_ = device_id;
        display_name_ = display_name.empty() ? "Infinity User" : display_name;
        os_name_ = os_name;
        avatar_color_ = avatar_color;
        republish = receiving_.load();
    }
    if (republish) publish_receive_mdns();
}

void TransferEngine::configure_storage(const std::string& save_dir, int parallel_streams) {
    std::lock_guard<std::mutex> lk(mu_);
    if (!save_dir.empty()) save_dir_ = save_dir;
    parallel_streams_ = std::clamp(parallel_streams, 1, 4);
}

std::string TransferEngine::local_ip() const {
    return pixelzero::native::Mdns::local_ipv4();
}

bool TransferEngine::start_receiving() {
    if (receiving_.load()) return true;
    uint16_t bound = 0;
    auto sock = tcp_listen(53317, bound);
    if (!sock.valid()) return false;

    server_sock_ = std::move(sock);
    listen_port_.store(bound);
    receiving_.store(true);

    publish_receive_mdns();
    accept_thread_ = std::thread([this]() { accept_loop(); });
    notify_ui();
    return true;
}

void TransferEngine::stop_receiving() {
    if (!receiving_.exchange(false)) return;
    std::string svc_name;
    {
        std::lock_guard<std::mutex> lk(mu_);
        svc_name = "inf_" + device_id_;
    }
    (void)pixelzero::native::Mdns::unpublish(svc_name);
    if (accept_thread_.joinable()) accept_thread_.join();
    server_sock_.reset();
    {
        std::lock_guard lk(join_mu_);
        interrupt_socket(join_socket_.get());
    }
    if (join_worker_.valid()) join_worker_.wait();
    notify_ui();
}

void TransferEngine::publish_receive_mdns() {
    pixelzero::native::MdnsService svc{};
    {
        std::lock_guard<std::mutex> lk(mu_);
        svc.name = "inf_" + device_id_;
        svc.service_type = kServiceTypePeer;
        svc.host = pixelzero::native::Mdns::local_ipv4();
        svc.port = listen_port_.load();
        svc.txt_records["id"] = device_id_;
        svc.txt_records["name"] = display_name_;
        svc.txt_records["os"] = os_name_;
        svc.txt_records["color"] = std::to_string(avatar_color_);
    }
    (void)pixelzero::native::Mdns::publish(svc);
}

void TransferEngine::start_discovery() {
    if (browsing_.exchange(true)) return;
    // Browse all Infinity services (both _infinity._tcp.local. and _infinity-grp._tcp.local.)
    (void)pixelzero::native::Mdns::browse("", [this](const pixelzero::native::MdnsService& svc, bool added) {
        if (svc.service_type != kServiceTypePeer && svc.service_type != kServiceTypeGroup) return;
        bool is_grp = (svc.service_type == kServiceTypeGroup);
        PeerInfo p{};
        auto get_txt = [&](const char* k, const std::string& def = {}) -> std::string {
            auto it = svc.txt_records.find(k);
            return it != svc.txt_records.end() ? it->second : def;
        };
        p.id = get_txt("id", svc.name);
        p.name = get_txt("name", svc.name);
        p.os = get_txt("os", "Device");
        p.host = svc.host;
        p.port = svc.port;
        try { p.avatar_color = static_cast<uint32_t>(std::stoul(get_txt("color", "58879"))); }
        catch (...) { p.avatar_color = 0x00E5FF; }
        p.is_group = is_grp;
        if (is_grp) {
            p.room_id = get_txt("room_id", p.id);
            p.room_name = get_txt("room_name", p.name);
            p.room_state = get_txt("state", "lobby");
            try { p.member_count = std::stoi(get_txt("members", "1")); } catch (...) { p.member_count = 1; }
        }

        {
            std::lock_guard<std::mutex> lk(mu_);
            if (p.id == device_id_ && !is_grp) return; // Never list self as receiver
            if (is_grp && group_.active && p.room_id == group_.room_id) return;
            auto& map = is_grp ? groups_ : peers_;
            if (added) map[p.id] = std::move(p);
            else map.erase(p.id);
        }
        notify_ui();
    });
}

void TransferEngine::stop_discovery() {
    if (!browsing_.exchange(false)) return;
    pixelzero::native::Mdns::stop_browse();
}

std::vector<PeerInfo> TransferEngine::discovered_peers() const {
    std::lock_guard<std::mutex> lk(mu_);
    std::vector<PeerInfo> out;
    out.reserve(peers_.size());
    for (const auto& [_, p] : peers_) out.push_back(p);
    return out;
}

std::vector<PeerInfo> TransferEngine::discovered_groups() const {
    std::lock_guard<std::mutex> lk(mu_);
    std::vector<PeerInfo> out;
    out.reserve(groups_.size());
    for (const auto& [_, g] : groups_) out.push_back(g);
    return out;
}

void TransferEngine::accept_loop() {
    // Keep ownership until each worker exits. Interrupt blocking reads before
    // joining so a silent peer cannot stall app shutdown for the I/O timeout.
    struct Worker {
        std::weak_ptr<UniqueSocket> socket;
        std::future<void> task;
    };
    std::vector<Worker> workers;
    while (receiving_.load()) {
        std::string ip;
        auto client = tcp_accept_timeout(server_sock_.get(), 350, ip);
        std::erase_if(workers, [](auto& w) {
            return w.task.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
        });
        if (!client.valid() || !receiving_.load() || workers.size() >= 32) continue;
        auto sock = std::make_shared<UniqueSocket>(std::move(client));
        workers.push_back({sock, std::async(std::launch::async, [this, sock, ip]() mutable {
            // Release the socket at return even if the future retains its callable.
            auto owner = std::move(sock);
            handle_incoming_connection(*owner, ip);
        })});
    }
    for (auto& w : workers) {
        if (auto sock = w.socket.lock()) interrupt_socket(sock->get());
    }
    // Timed waits below also check receiving_ in case registration races stop.
    for (auto& w : workers) w.task.wait();
}

void TransferEngine::handle_incoming_connection(UniqueSocket& sock, std::string peer_ip) {
    Frame first{};
    if (!recv_frame(sock.get(), first)) return;

    if (first.type == "OFFER") {
        handle_offer_connection(sock, first, peer_ip);
    } else if (first.type == "DATA") {
        handle_data_connection(sock, first, peer_ip);
    } else if (first.type == "JOIN_REQ") {
        handle_group_join_connection(sock, first, peer_ip);
    } else if (first.type == "ROOM_START" || first.type == "ROOM_STATE" || first.type == "ROOM_LEAVE") {
        handle_group_control_connection(sock, first);
    }
}

void TransferEngine::handle_offer_connection(UniqueSocket& sock, const Frame& first_frame, const std::string& peer_ip) {
    auto ctx = std::make_shared<PendingOfferContext>();
    ctx->offer.offer_id = first_frame.fields.count("session_id") ? first_frame.fields.at("session_id") : random_id();
    ctx->offer.sender.id = first_frame.fields.count("sender_id") ? first_frame.fields.at("sender_id") : peer_ip;
    ctx->offer.sender.name = first_frame.fields.count("sender_name") ? first_frame.fields.at("sender_name") : peer_ip;
    ctx->offer.sender.os = first_frame.fields.count("sender_os") ? first_frame.fields.at("sender_os") : "Device";
    ctx->offer.sender.host = peer_ip;
    try {
        if (first_frame.fields.count("sender_color"))
            ctx->offer.sender.avatar_color = static_cast<uint32_t>(std::stoul(first_frame.fields.at("sender_color")));
    } catch (...) {}
    ctx->offer.is_group_transfer = (first_frame.fields.count("is_group") && first_frame.fields.at("is_group") == "1");

    const auto& fields = first_frame.fields;
    uint64_t count = 0;
    if (ctx->offer.offer_id.empty() || !fields.contains("file_count") ||
        !read_size(fields.at("file_count"), count) || !count || count > fields.size() / 3) return;
    std::unordered_set<std::string> ids;
    for (uint64_t i = 0; i < count; ++i) {
        const auto key = std::to_string(i);
        if (!fields.contains("fid_" + key) || !fields.contains("fname_" + key) ||
            !fields.contains("fsize_" + key)) return;
        TransferFileItem item{};
        item.file_id = fields.at("fid_" + key);
        item.name = fields.at("fname_" + key);
        if (item.file_id.empty() || item.name.empty() || !ids.insert(item.file_id).second ||
            !read_size(fields.at("fsize_" + key), item.size_bytes) ||
            item.size_bytes > UINT64_MAX - ctx->offer.total_bytes) return;
        ctx->offer.total_bytes += item.size_bytes;
        ctx->offer.files.push_back(std::move(item));
    }

    // Auto-accept if: (a) Group Transfer Mode is active, OR (b) sender UUID is marked "Always Allow" in Devices!
    bool auto_accept = false;
    bool trusted_auto = false;
    std::function<void(const PeerInfo&)> on_peer_seen_fn;
    std::function<bool(const std::string&)> is_trusted_fn;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (ctx->offer.is_group_transfer && group_.active && group_.in_transfer_mode) {
            auto_accept = true;
        }
        on_peer_seen_fn = cbs_.on_peer_seen;
        is_trusted_fn = cbs_.is_peer_trusted;
    }
    if (on_peer_seen_fn) on_peer_seen_fn(ctx->offer.sender);
    if (!auto_accept && is_trusted_fn && is_trusted_fn(ctx->offer.sender.id)) {
        auto_accept = true;
        trusted_auto = true;
    }

    int decision = 0;
    if (auto_accept) {
        decision = 1;
    } else {
        Callbacks cbs_copy;
        {
            std::unique_lock lk(mu_);
            if (!pending_offers_.empty() || session_.state == TransferState::Active ||
                session_.state == TransferState::WaitingAccept) {
                lk.unlock();
                (void)send_frame(sock.get(), {"DECLINE", {{"reason", "Receiver busy"}}});
                return;
            }
            pending_offers_[ctx->offer.offer_id] = ctx;
            cbs_copy = cbs_;
        }
        if (cbs_copy.on_incoming_offer) cbs_copy.on_incoming_offer(ctx->offer);
        notify_ui();

        // Wait up to 45s for user decision so socket never hangs forever
        std::unique_lock<std::mutex> ulk(ctx->mu);
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(45);
        while (!ctx->decision && receiving_.load() && std::chrono::steady_clock::now() < deadline)
            ctx->cv.wait_for(ulk, std::chrono::milliseconds(100));
        decision = ctx->decision;

        std::lock_guard<std::mutex> lk(mu_);
        pending_offers_.erase(ctx->offer.offer_id);
    }

    if (decision != 1) {
        Frame dec{};
        dec.type = "DECLINE";
        dec.fields["session_id"] = ctx->offer.offer_id;
        dec.fields["reason"] = (decision == -1) ? "Declined by receiver" : "Request timed out";
        (void)send_frame(sock.get(), dec);
        for (const auto& f : ctx->offer.files) {
            record_history(f.name, f.size_bytes, ctx->offer.sender.name, "Received", "Declined", "");
        }
        notify_ui();
        return;
    }

    // Accepted! Prepare active receive session
    auto rx = std::make_shared<ActiveReceiveSession>();
    rx->session_id = ctx->offer.offer_id;
    rx->sender = ctx->offer.sender;
    rx->remaining_files.store(static_cast<int>(ctx->offer.files.size()));
    int max_streams = 3;
    Callbacks cbs_copy;
    {
        std::unique_lock lk(mu_);
        if (!receiving_.load() || !pending_offers_.empty() || session_.state == TransferState::Active ||
            session_.state == TransferState::WaitingAccept) {
            lk.unlock();
            (void)send_frame(sock.get(), {"DECLINE", {{"reason", "Receiver busy"}}});
            return;
        }
        rx->save_dir = save_dir_;
        max_streams = parallel_streams_;
        cancel_flag_.store(false);
        active_rx_ = rx;

        session_ = TransferSessionSnapshot{};
        session_.session_id = ctx->offer.offer_id;
        session_.direction = TransferDirection::Receiving;
        session_.state = TransferState::Active;
        session_.peer = ctx->offer.sender;
        session_.files = ctx->offer.files;
        session_.total_bytes = ctx->offer.total_bytes;
        session_.status_message = "Receiving from " + ctx->offer.sender.name + "...";
        for (size_t i = 0; i < session_.files.size(); ++i) {
            rx->file_index_by_id[session_.files[i].file_id] = i;
        }
        cbs_copy = cbs_;
    }

    Frame acc{};
    acc.type = "ACCEPT";
    acc.fields["session_id"] = ctx->offer.offer_id;
    acc.fields["max_streams"] = std::to_string(max_streams);
    if (!send_frame(sock.get(), acc)) {
        {
            std::lock_guard lk(mu_);
            if (active_rx_ != rx) return;
            rx->cancelled.store(true);
            session_.state = TransferState::Failed;
            session_.status_message = "Sender disconnected";
        }
        notify_ui();
        return;
    }

    if (!trusted_auto && cbs_copy.on_enter_transfer_screen) {
        cbs_copy.on_enter_transfer_screen();
    } else if (trusted_auto && cbs_copy.on_toast) {
        cbs_copy.on_toast("Auto-receiving from " + ctx->offer.sender.name + "...");
    }
    notify_ui();

    // Large files can keep the data sockets busy while the control socket
    // stays quiet. Only time out when the entire session has stopped moving.
    auto last_activity = std::chrono::steady_clock::now();
    uint64_t previous_bytes = 0;
    while (!rx->cancelled.load() && !cancel_flag_.load() && receiving_.load()) {
        {
            std::lock_guard lk(mu_);
            if (active_rx_ != rx || session_.state != TransferState::Active) return;
            if (previous_bytes != session_.transferred_bytes) {
                previous_bytes = session_.transferred_bytes;
                last_activity = std::chrono::steady_clock::now();
            }
        }
        if (std::chrono::steady_clock::now() - last_activity > std::chrono::seconds(45)) break;
#ifdef _WIN32
        WSAPOLLFD descriptor{sock.get(), POLLRDNORM, 0};
        const int ready = WSAPoll(&descriptor, 1, 500);
#else
        pollfd descriptor{sock.get(), POLLIN, 0};
        const int ready = ::poll(&descriptor, 1, 500);
#endif
        if (ready == 0) continue;
        if (ready < 0) break;
        Frame ctrl{};
        if (!recv_frame(sock.get(), ctrl, &cancel_flag_)) break;
        if (ctrl.type == "CANCEL") {
            rx->cancelled.store(true);
            {
                std::lock_guard<std::mutex> lk(mu_);
                if (active_rx_ != rx || session_.state != TransferState::Active) return;
                session_.state = TransferState::Cancelled;
                session_.status_message = "Cancelled by sender";
            }
            notify_ui();
            break;
        } else if (ctrl.type == "SESSION_DONE") {
            break;
        } else if (ctrl.type == "PING") {
            Frame pong{.type = "PONG"};
            (void)send_frame(sock.get(), pong);
        }
    }

    bool failed = false;
    {
        std::lock_guard lk(mu_);
        if (active_rx_ != rx) return;
        if (session_.state == TransferState::Active) {
            rx->cancelled.store(true);
            session_.state = TransferState::Failed;
            session_.status_message = "Transfer ended before all files arrived";
            failed = true;
        }
    }
    if (failed) notify_ui();
    if (cancel_flag_.load()) {
        Frame c{.type = "CANCEL"};
        c.fields["session_id"] = rx->session_id;
        (void)send_frame(sock.get(), c);
        rx->cancelled.store(true);
    }
}

void TransferEngine::handle_data_connection(UniqueSocket& sock, const Frame& first_frame, const std::string& peer_ip) {
    std::string sid = first_frame.fields.count("session_id") ? first_frame.fields.at("session_id") : "";
    std::shared_ptr<ActiveReceiveSession> rx;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (active_rx_ && active_rx_->session_id == sid && active_rx_->sender.host == peer_ip) rx = active_rx_;
    }
    if (!rx) return;

    std::vector<uint8_t> buf(kChunkSize);
    const auto t0 = rx->started;

    while (!rx->cancelled.load() && !cancel_flag_.load()) {
        Frame hdr{};
        if (!recv_frame(sock.get(), hdr, &cancel_flag_)) break;
        if (hdr.type == "DATA_END") break;
        if (hdr.type != "FILE_HDR") break;

        std::string fid = hdr.fields.count("file_id") ? hdr.fields.at("file_id") : "";
        std::string fname = hdr.fields.count("name") ? hdr.fields.at("name") : "file";
        uint64_t fsize = 0;
        // Claim exactly one file from the accepted offer before opening a writer.
        size_t index;
        {
            std::lock_guard lk(mu_);
            if (active_rx_ != rx || session_.state != TransferState::Active) return;
            auto it = rx->file_index_by_id.find(fid);
            if (it == rx->file_index_by_id.end() || !hdr.fields.contains("name") ||
                !hdr.fields.contains("size") || !read_size(hdr.fields.at("size"), fsize)) return;
            index = it->second;
            auto& file = session_.files[index];
            if (file.status != "Queued" || file.name != fname || file.size_bytes != fsize) return;
            file.status = "Transferring";
        }

        // The writer chooses the final suffix at commit. Keep fallback folders
        // local to this stream, since other workers share the receive session.
        const auto filename = sanitize_filename(fname);
        AtomicPartFile writer;
        if (!writer.open(fs::path(rx->save_dir) / filename) &&
            !writer.open(fs::path(pixelzero::native::FileSystem::downloads_dir()) / filename)) {
            (void)writer.open(fs::path(pixelzero::native::FileSystem::app_documents_dir()) / filename);
        }
        if (!writer.is_open()) {
            {
                std::lock_guard<std::mutex> lk(mu_);
                if (active_rx_ != rx) return;
                session_.files[index].status = "Failed";
                if (session_.state == TransferState::Active) {
                    session_.state = TransferState::Failed;
                    session_.status_message = "Could not create the destination file";
                }
            }
            record_history(fname, fsize, rx->sender.name, "Received", "Failed", "");
            notify_ui();
            break;
        }

        notify_progress();

        uint64_t got_file = 0;
        bool ok = true;
        auto last_ui = std::chrono::steady_clock::now();
        while (got_file < fsize) {
            if (rx->cancelled.load() || cancel_flag_.load()) { ok = false; break; }
            size_t want = static_cast<size_t>(std::min<uint64_t>(fsize - got_file, buf.size()));
            if (!recv_all(sock.get(), buf.data(), want, &cancel_flag_)) { ok = false; break; }
            if (!writer.write(buf.data(), want)) { ok = false; break; }
            got_file += want;

            auto now = std::chrono::steady_clock::now();
            {
                std::lock_guard<std::mutex> lk(mu_);
                if (active_rx_ != rx) return;
                session_.transferred_bytes += want;
                session_.files[index].transferred_bytes = got_file;
                double sec = std::chrono::duration<double>(now - t0).count();
                if (sec > 0.05) session_.speed_bps = static_cast<double>(session_.transferred_bytes) / sec;
            }
            if (std::chrono::duration_cast<std::chrono::milliseconds>(now - last_ui).count() >= 100) {
                last_ui = now;
                notify_progress();
            }
        }

        // Flush and publish independently. Never hold the UI mutex across disk I/O.
        const bool cancelled = rx->cancelled.load() || cancel_flag_.load();
        const bool saved = ok && !cancelled && writer.commit();
        bool finished = false;
        {
            std::lock_guard lk(mu_);
            if (active_rx_ != rx) return;
            auto& file = session_.files[index];
            if (saved) {
                const auto& dest = writer.final_path();
                file.status = "Done";
                file.name = dest.filename().string();
                file.local_path = dest.generic_string();
                finished = rx->remaining_files.fetch_sub(1) == 1;
                if (finished && session_.state == TransferState::Active) {
                    session_.state = TransferState::Completed;
                    session_.status_message = pixelzero::compile_time_platform() == pixelzero::TargetPlatform::IOS
                        ? "Saved to Files App (On My iPhone / Infinity)"
                        : "Saved to " + dest.parent_path().generic_string();
                }
            } else {
                file.status = cancelled ? "Cancelled" : "Failed";
                if (session_.state == TransferState::Active) {
                    session_.state = cancelled ? TransferState::Cancelled : TransferState::Failed;
                    session_.status_message = cancelled ? "Transfer cancelled" : "Transfer failed";
                }
            }
        }
        if (!saved) {
            writer.abort();
            record_history(fname, fsize, rx->sender.name, "Received", cancelled ? "Cancelled" : "Failed", "");
            notify_ui();
            break;
        }
        const auto& dest = writer.final_path();
        const bool acknowledged = send_frame(sock.get(), {"FILE_DONE", {{"file_id", fid}}});
        record_history(dest.filename().string(), fsize, rx->sender.name, "Received", "Completed", dest.generic_string());
        if (finished) notify_ui();
        else notify_progress();
        if (!acknowledged) break;
    }
}

void TransferEngine::respond_to_offer(const std::string& offer_id, bool accept) {
    std::shared_ptr<PendingOfferContext> ctx;
    {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = pending_offers_.find(offer_id);
        if (it != pending_offers_.end()) ctx = it->second;
    }
    if (!ctx) return;
    {
        std::lock_guard<std::mutex> lk(ctx->mu);
        ctx->decision = accept ? 1 : -1;
    }
    ctx->cv.notify_all();
}

void TransferEngine::send_files_to_peer(const PeerInfo& peer, const std::vector<std::string>& file_paths) {
    if (file_paths.empty()) return;
    if (has_active_transfer()) return;
    if (send_thread_.joinable()) {
        send_thread_.join();
    }

    std::vector<TransferFileItem> items;
    uint64_t total = 0;
    for (size_t i = 0; i < file_paths.size(); ++i) {
        std::error_code ec;
        fs::path p(file_paths[i]);
        if (!fs::is_regular_file(p, ec)) continue;
        uint64_t sz = fs::file_size(p, ec);
        if (ec) continue;
        TransferFileItem item{};
        item.file_id = std::to_string(i);
        item.name = p.filename().string();
        item.local_path = p.generic_string();
        item.size_bytes = sz;
        total += sz;
        items.push_back(std::move(item));
    }
    if (items.empty()) return;

    Callbacks cbs_copy;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (session_.state == TransferState::Active || session_.state == TransferState::WaitingAccept) return;
        active_rx_.reset();
        cancel_flag_.store(false);
        session_ = TransferSessionSnapshot{};
        session_.session_id = random_id();
        session_.direction = TransferDirection::Sending;
        session_.state = TransferState::WaitingAccept;
        session_.peer = peer;
        session_.files = items;
        session_.total_bytes = total;
        session_.status_message = "Waiting for " + peer.name + " to accept...";
        cbs_copy = cbs_;
    }

    if (cbs_copy.on_enter_transfer_screen) cbs_copy.on_enter_transfer_screen();
    notify_ui();

    send_thread_ = std::thread([this, peer, items = std::move(items)]() mutable {
        send_files_worker(peer, std::move(items), false, {});
    });
}

bool TransferEngine::transfer_batch_to_single_peer(const PeerInfo& target,
                                                   const std::vector<TransferFileItem>& files,
                                                   bool auto_accept_group,
                                                   uint64_t& shared_transferred,
                                                   std::chrono::steady_clock::time_point start_tp) {
    auto ctrl_sock = tcp_connect_timeout(target.host, target.port, 5000, &cancel_flag_);
    if (!ctrl_sock.valid()) {
        {
            std::lock_guard<std::mutex> lk(mu_);
            if (!auto_accept_group) {
                session_.state = TransferState::Failed;
                session_.status_message = "Could not connect to " + target.name + " (" + target.host + ":" + std::to_string(target.port) + ")";
            }
        }
        notify_ui();
        return false;
    }

    std::string sid = random_id();
    Frame offer{.type = "OFFER"};
    offer.fields["session_id"] = sid;
    {
        std::lock_guard<std::mutex> lk(mu_);
        offer.fields["sender_id"] = device_id_;
        offer.fields["sender_name"] = display_name_;
        offer.fields["sender_os"] = os_name_;
        offer.fields["sender_color"] = std::to_string(avatar_color_);
    }
    offer.fields["is_group"] = auto_accept_group ? "1" : "0";
    offer.fields["file_count"] = std::to_string(files.size());
    for (size_t i = 0; i < files.size(); ++i) {
        std::string idx = std::to_string(i);
        offer.fields["fid_" + idx] = files[i].file_id;
        offer.fields["fname_" + idx] = files[i].name;
        offer.fields["fsize_" + idx] = std::to_string(files[i].size_bytes);
    }

    if (!send_frame(ctrl_sock.get(), offer, &cancel_flag_)) return false;

    // Wait for ACCEPT or DECLINE (poll with 45s timeout)
    set_socket_io_timeouts(ctrl_sock.get(), 45000);
    Frame resp{};
    if (!recv_frame(ctrl_sock.get(), resp, &cancel_flag_)) {
        {
            std::lock_guard<std::mutex> lk(mu_);
            if (!auto_accept_group) {
                session_.state = cancel_flag_.load() ? TransferState::Cancelled : TransferState::Failed;
                session_.status_message = cancel_flag_.load() ? "Transfer cancelled" : "No response from receiver";
            }
        }
        notify_ui();
        return false;
    }

    if (resp.type != "ACCEPT") {
        std::string reason = resp.fields.count("reason") ? resp.fields.at("reason") : "Declined by receiver";
        if (!auto_accept_group) {
            std::lock_guard<std::mutex> lk(mu_);
            for (auto& file : session_.files) file.status = "Declined";
            session_.state = TransferState::Declined;
            session_.status_message = reason;
        }
        for (const auto& f : files) {
            record_history(f.name, f.size_bytes, target.name, "Sent", "Declined", f.local_path);
        }
        notify_ui();
        return false;
    }

    int peer_max = 3;
    try { if (resp.fields.count("max_streams")) peer_max = std::stoi(resp.fields.at("max_streams")); } catch (...) {}
    int streams = 1;
    {
        std::lock_guard<std::mutex> lk(mu_);
        streams = std::clamp(std::min(parallel_streams_, peer_max), 1, static_cast<int>(files.size()));
        session_.state = TransferState::Active;
        session_.status_message = auto_accept_group
            ? ("Broadcasting to " + target.name + "...")
            : ("Sending to " + target.name + " (" + std::to_string(streams) + " streams)");
    }
    notify_ui();

    // Multi-connection worker pool: up to `streams` parallel TCP data sockets
    std::atomic<size_t> next_idx{0};
    std::atomic<bool> any_error{false};
    std::vector<std::thread> workers;
    workers.reserve(static_cast<size_t>(streams));

    for (int w = 0; w < streams; ++w) {
        workers.emplace_back([&]() {
            auto data_sock = tcp_connect_timeout(target.host, target.port, 5000, &cancel_flag_);
            if (!data_sock.valid()) { any_error.store(true); return; }

            Frame data_init{.type = "DATA"};
            data_init.fields["session_id"] = sid;
            if (!send_frame(data_sock.get(), data_init, &cancel_flag_)) { any_error.store(true); return; }

            std::vector<uint8_t> buf(kChunkSize);
            while (!cancel_flag_.load() && !any_error.load()) {
                size_t idx = next_idx.fetch_add(1);
                if (idx >= files.size()) break;
                const auto& f = files[idx];

                {
                    std::lock_guard<std::mutex> lk(mu_);
                    if (idx < session_.files.size()) session_.files[idx].status = "Transferring";
                }
                notify_progress();

                Frame fhdr{.type = "FILE_HDR"};
                fhdr.fields["file_id"] = f.file_id;
                fhdr.fields["name"] = f.name;
                fhdr.fields["size"] = std::to_string(f.size_bytes);
                if (!send_frame(data_sock.get(), fhdr, &cancel_flag_)) { any_error.store(true); break; }

                std::ifstream ifs(fs::path(f.local_path), std::ios::binary);
                if (!ifs) { any_error.store(true); break; }

                uint64_t sent_file = 0;
                auto last_ui = std::chrono::steady_clock::now();
                bool ok = true;
                while (sent_file < f.size_bytes) {
                    if (cancel_flag_.load()) { ok = false; break; }
                    size_t want = static_cast<size_t>(std::min<uint64_t>(f.size_bytes - sent_file, buf.size()));
                    ifs.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(want));
                    size_t got = static_cast<size_t>(ifs.gcount());
                    if (got == 0) { ok = false; break; }
                    if (!send_all(data_sock.get(), buf.data(), got, &cancel_flag_)) { ok = false; break; }
                    sent_file += got;

                    auto now = std::chrono::steady_clock::now();
                    {
                        std::lock_guard<std::mutex> lk(mu_);
                        shared_transferred += got;
                        session_.transferred_bytes = shared_transferred;
                        if (!auto_accept_group && idx < session_.files.size()) {
                            session_.files[idx].transferred_bytes = sent_file;
                        }
                        double sec = std::chrono::duration<double>(now - start_tp).count();
                        if (sec > 0.05) session_.speed_bps = static_cast<double>(shared_transferred) / sec;
                    }
                    if (std::chrono::duration_cast<std::chrono::milliseconds>(now - last_ui).count() >= 100) {
                        last_ui = now;
                        notify_progress();
                    }
                }

                if (!ok) { any_error.store(true); break; }
                Frame ack{};
                if (!recv_frame(data_sock.get(), ack, &cancel_flag_) || ack.type != "FILE_DONE" ||
                    !ack.fields.contains("file_id") || ack.fields.at("file_id") != f.file_id) {
                    any_error.store(true);
                    break;
                }
                {
                    std::lock_guard<std::mutex> lk(mu_);
                    if (!auto_accept_group && idx < session_.files.size()) {
                        session_.files[idx].status = "Done";
                        session_.files[idx].transferred_bytes = f.size_bytes;
                    }
                }
                record_history(f.name, f.size_bytes, target.name, "Sent", "Completed", f.local_path);
                notify_progress();
            }

            Frame endf{.type = "DATA_END"};
            (void)send_frame(data_sock.get(), endf);
        });
    }

    for (auto& t : workers) if (t.joinable()) t.join();

    if (cancel_flag_.load()) {
        Frame c{.type = "CANCEL"};
        c.fields["session_id"] = sid;
        (void)send_frame(ctrl_sock.get(), c);
        return false;
    }

    Frame done{.type = "SESSION_DONE"};
    done.fields["session_id"] = sid;
    (void)send_frame(ctrl_sock.get(), done);
    return !any_error.load();
}

void TransferEngine::send_files_worker(PeerInfo target, std::vector<TransferFileItem> files, bool is_group,
                                       std::vector<PeerInfo> group_targets) {
    auto start_tp = std::chrono::steady_clock::now();
    uint64_t shared_transferred = 0;

    if (!is_group) {
        bool ok = transfer_batch_to_single_peer(target, files, false, shared_transferred, start_tp);
        std::lock_guard<std::mutex> lk(mu_);
        if (ok) {
            session_.state = TransferState::Completed;
            session_.status_message = "Sent " + std::to_string(files.size()) + " file(s) to " + target.name;
        } else if (session_.state == TransferState::Active || session_.state == TransferState::WaitingAccept) {
            session_.state = cancel_flag_.load() ? TransferState::Cancelled : TransferState::Failed;
            session_.status_message = cancel_flag_.load() ? "Transfer cancelled" : "Transfer failed";
        }
    } else {
        int succeeded = 0;
        for (const auto& peer : group_targets) {
            if (cancel_flag_.load()) break;
            if (transfer_batch_to_single_peer(peer, files, true, shared_transferred, start_tp)) {
                ++succeeded;
            }
        }
        std::lock_guard<std::mutex> lk(mu_);
        for (auto& f : session_.files) {
            f.status = cancel_flag_.load() ? "Cancelled" : (succeeded > 0 ? "Done" : "Failed");
            if (succeeded > 0 && !cancel_flag_.load()) f.transferred_bytes = f.size_bytes;
        }
        if (cancel_flag_.load()) {
            session_.state = TransferState::Cancelled;
            session_.status_message = "Group transfer cancelled";
        } else if (succeeded == static_cast<int>(group_targets.size())) {
            session_.state = TransferState::Completed;
            session_.status_message = "Sent to all " + std::to_string(succeeded) + " group members";
        } else {
            session_.state = TransferState::Failed;
            session_.status_message = "Delivered to " + std::to_string(succeeded) + "/" + std::to_string(group_targets.size()) + " members";
        }
    }
    notify_ui();
}

void TransferEngine::cancel_active_transfer() {
    cancel_flag_.store(true);
    std::shared_ptr<ActiveReceiveSession> rx;
    {
        std::lock_guard<std::mutex> lk(mu_);
        rx = active_rx_;
        if (session_.state == TransferState::Active || session_.state == TransferState::WaitingAccept) {
            session_.state = TransferState::Cancelled;
            session_.status_message = "Transfer cancelled";
        }
    }
    if (rx) rx->cancelled.store(true);
    notify_ui();
}

// ===========================================================================
// Group Sharing Mode
// ===========================================================================

bool TransferEngine::create_group(const std::string& room_name) {
    if (!start_receiving()) return false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        group_ = GroupRoomSnapshot{};
        group_.active = true;
        group_.is_host = true;
        group_.in_transfer_mode = false;
        group_.room_id = random_id();
        group_.room_name = room_name.empty() ? (display_name_ + "'s Group") : room_name;

        PeerInfo self{};
        self.id = device_id_;
        self.name = display_name_;
        self.os = os_name_;
        self.host = pixelzero::native::Mdns::local_ipv4();
        self.port = listen_port_.load();
        self.avatar_color = avatar_color_;

        group_.host = self;
        group_.members.push_back(self);
        group_.status_text = "Lobby open — waiting for members to join";
    }
    publish_group_mdns();
    notify_ui();
    return true;
}

void TransferEngine::publish_group_mdns() {
    pixelzero::native::MdnsService svc{};
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!group_.active || !group_.is_host) return;
        svc.name = "grp_" + group_.room_id;
        svc.service_type = kServiceTypeGroup;
        svc.host = pixelzero::native::Mdns::local_ipv4();
        svc.port = listen_port_.load();
        svc.txt_records["id"] = group_.room_id;
        svc.txt_records["room_id"] = group_.room_id;
        svc.txt_records["room_name"] = group_.room_name;
        svc.txt_records["name"] = group_.host.name;
        svc.txt_records["os"] = os_name_;
        svc.txt_records["color"] = std::to_string(avatar_color_);
        svc.txt_records["members"] = std::to_string(group_.members.size());
        svc.txt_records["state"] = group_.in_transfer_mode ? "active" : "lobby";
    }
    (void)pixelzero::native::Mdns::publish(svc);
}

void TransferEngine::handle_group_join_connection(UniqueSocket& sock, const Frame& first_frame, const std::string& peer_ip) {
    auto ctx = std::make_shared<PendingJoinContext>();
    ctx->req.req_id = random_id();
    ctx->req.peer.id = first_frame.fields.count("peer_id") ? first_frame.fields.at("peer_id") : peer_ip;
    ctx->req.peer.name = first_frame.fields.count("peer_name") ? first_frame.fields.at("peer_name") : peer_ip;
    ctx->req.peer.os = first_frame.fields.count("peer_os") ? first_frame.fields.at("peer_os") : "Device";
    ctx->req.peer.host = peer_ip;
    try {
        if (first_frame.fields.count("peer_port"))
            ctx->req.peer.port = static_cast<uint16_t>(std::stoi(first_frame.fields.at("peer_port")));
        if (first_frame.fields.count("peer_color"))
            ctx->req.peer.avatar_color = static_cast<uint32_t>(std::stoul(first_frame.fields.at("peer_color")));
    } catch (...) {}

    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!group_.active || !group_.is_host) {
            Frame rej{.type = "JOIN_REJECT"};
            rej.fields["reason"] = "Group is no longer active";
            (void)send_frame(sock.get(), rej);
            return;
        }
        pending_joins_[ctx->req.req_id] = ctx;
        group_.pending_requests.push_back(ctx->req);
    }
    notify_ui();

    std::unique_lock<std::mutex> ulk(ctx->mu);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(45);
    while (!ctx->decision && receiving_.load() && std::chrono::steady_clock::now() < deadline)
        ctx->cv.wait_for(ulk, std::chrono::milliseconds(100));
    int dec = ctx->decision;

    {
        std::lock_guard<std::mutex> lk(mu_);
        pending_joins_.erase(ctx->req.req_id);
        group_.pending_requests.erase(
            std::remove_if(group_.pending_requests.begin(), group_.pending_requests.end(),
                           [&](const GroupJoinRequest& r) { return r.req_id == ctx->req.req_id; }),
            group_.pending_requests.end());
    }

    if (dec != 1) {
        Frame rej{.type = "JOIN_REJECT"};
        rej.fields["reason"] = "Host declined join request";
        (void)send_frame(sock.get(), rej);
        notify_ui();
        return;
    }

    Frame acc{.type = "JOIN_ACCEPT"};
    {
        std::lock_guard<std::mutex> lk(mu_);
        bool exists = false;
        for (auto& m : group_.members) {
            if (m.id == ctx->req.peer.id) { m = ctx->req.peer; exists = true; break; }
        }
        if (!exists) group_.members.push_back(ctx->req.peer);
        acc.fields["room_id"] = group_.room_id;
        acc.fields["room_name"] = group_.room_name;
        acc.fields["member_count"] = std::to_string(group_.members.size());
        for (size_t i = 0; i < group_.members.size(); ++i) {
            std::string k = std::to_string(i);
            acc.fields["mid_" + k] = group_.members[i].id;
            acc.fields["mname_" + k] = group_.members[i].name;
            acc.fields["mos_" + k] = group_.members[i].os;
            acc.fields["mhost_" + k] = group_.members[i].host;
            acc.fields["mport_" + k] = std::to_string(group_.members[i].port);
            acc.fields["mcolor_" + k] = std::to_string(group_.members[i].avatar_color);
        }
    }
    (void)send_frame(sock.get(), acc);
    publish_group_mdns();
    notify_ui();
}

void TransferEngine::respond_to_join_request(const std::string& req_id, bool accept) {
    std::shared_ptr<PendingJoinContext> ctx;
    {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = pending_joins_.find(req_id);
        if (it != pending_joins_.end()) ctx = it->second;
    }
    if (!ctx) return;
    {
        std::lock_guard<std::mutex> lk(ctx->mu);
        ctx->decision = accept ? 1 : -1;
    }
    ctx->cv.notify_all();
}

void TransferEngine::broadcast_room_frame(const Frame& frame) {
    std::vector<PeerInfo> targets;
    std::string my_id;
    {
        std::lock_guard<std::mutex> lk(mu_);
        my_id = device_id_;
        targets = group_.members;
    }
    for (const auto& m : targets) {
        if (m.id == my_id) continue;
        std::thread([m, frame]() {
            auto s = tcp_connect_timeout(m.host, m.port, 4000);
            if (s.valid()) (void)send_frame(s.get(), frame);
        }).detach();
    }
}

void TransferEngine::start_group_transfer_mode() {
    Frame start{.type = "ROOM_START"};
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!group_.active || !group_.is_host) return;
        group_.in_transfer_mode = true;
        group_.status_text = "Group Transfer Active (" + std::to_string(group_.members.size()) + " devices)";
        start.fields["room_id"] = group_.room_id;
        start.fields["room_name"] = group_.room_name;
        start.fields["member_count"] = std::to_string(group_.members.size());
        for (size_t i = 0; i < group_.members.size(); ++i) {
            std::string k = std::to_string(i);
            start.fields["mid_" + k] = group_.members[i].id;
            start.fields["mname_" + k] = group_.members[i].name;
            start.fields["mos_" + k] = group_.members[i].os;
            start.fields["mhost_" + k] = group_.members[i].host;
            start.fields["mport_" + k] = std::to_string(group_.members[i].port);
            start.fields["mcolor_" + k] = std::to_string(group_.members[i].avatar_color);
        }
    }
    publish_group_mdns();
    broadcast_room_frame(start);
    notify_ui();
}

void TransferEngine::join_group(const PeerInfo& group_peer) {
    (void)start_receiving();
    if (join_worker_.valid() && join_worker_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    join_worker_ = std::async(std::launch::async, [this, group_peer]() {
        auto connection = tcp_connect_timeout(group_peer.host, group_peer.port, 5000);
        {
            std::lock_guard lk(join_mu_);
            if (!receiving_.load()) return;
            join_socket_ = std::move(connection);
        }
        auto& sock = join_socket_;
        struct CloseOnExit {
            TransferEngine& engine;
            ~CloseOnExit() {
                std::lock_guard lk(engine.join_mu_);
                engine.join_socket_.reset();
            }
        } close{*this};
        if (!sock.valid()) {
            Callbacks cbs_copy;
            { std::lock_guard<std::mutex> lk(mu_); cbs_copy = cbs_; }
            if (cbs_copy.on_toast) cbs_copy.on_toast("Could not reach group host");
            return;
        }
        Frame req{.type = "JOIN_REQ"};
        {
            std::lock_guard<std::mutex> lk(mu_);
            req.fields["peer_id"] = device_id_;
            req.fields["peer_name"] = display_name_;
            req.fields["peer_os"] = os_name_;
            req.fields["peer_port"] = std::to_string(listen_port_.load());
            req.fields["peer_color"] = std::to_string(avatar_color_);
        }
        if (!send_frame(sock.get(), req)) return;

        set_socket_io_timeouts(sock.get(), 45000);
        Frame resp{};
        if (!recv_frame(sock.get(), resp) || resp.type != "JOIN_ACCEPT") {
            Callbacks cbs_copy;
            { std::lock_guard<std::mutex> lk(mu_); cbs_copy = cbs_; }
            if (cbs_copy.on_toast) cbs_copy.on_toast("Join request declined or timed out");
            return;
        }

        {
            std::lock_guard<std::mutex> lk(mu_);
            group_ = GroupRoomSnapshot{};
            group_.active = true;
            group_.is_host = false;
            group_.in_transfer_mode = false;
            group_.room_id = resp.fields["room_id"];
            group_.room_name = resp.fields["room_name"];
            group_.host = group_peer;
            group_.status_text = "Joined lobby - waiting for host to start transfer";
            int cnt = 0;
            try { cnt = std::stoi(resp.fields["member_count"]); } catch (...) {}
            for (int i = 0; i < cnt; ++i) {
                std::string k = std::to_string(i);
                PeerInfo m{};
                m.id = resp.fields["mid_" + k];
                m.name = resp.fields["mname_" + k];
                m.os = resp.fields["mos_" + k];
                m.host = resp.fields["mhost_" + k];
                try { m.port = static_cast<uint16_t>(std::stoi(resp.fields["mport_" + k])); } catch (...) {}
                try { m.avatar_color = static_cast<uint32_t>(std::stoul(resp.fields["mcolor_" + k])); } catch (...) {}
                group_.members.push_back(std::move(m));
            }
        }
        notify_ui();
    });
}

void TransferEngine::handle_group_control_connection(UniqueSocket&, const Frame& frame) {
    if (frame.type == "ROOM_START" || frame.type == "ROOM_STATE") {
        std::lock_guard<std::mutex> lk(mu_);
        if (!group_.active) return;
        group_.members.clear();
        int cnt = 0;
        try { cnt = std::stoi(frame.fields.at("member_count")); } catch (...) {}
        for (int i = 0; i < cnt; ++i) {
            std::string k = std::to_string(i);
            PeerInfo m{};
            m.id = frame.fields.count("mid_" + k) ? frame.fields.at("mid_" + k) : "";
            m.name = frame.fields.count("mname_" + k) ? frame.fields.at("mname_" + k) : "";
            m.os = frame.fields.count("mos_" + k) ? frame.fields.at("mos_" + k) : "";
            m.host = frame.fields.count("mhost_" + k) ? frame.fields.at("mhost_" + k) : "";
            try { if (frame.fields.count("mport_" + k)) m.port = static_cast<uint16_t>(std::stoi(frame.fields.at("mport_" + k))); } catch (...) {}
            try { if (frame.fields.count("mcolor_" + k)) m.avatar_color = static_cast<uint32_t>(std::stoul(frame.fields.at("mcolor_" + k))); } catch (...) {}
            group_.members.push_back(std::move(m));
        }
        if (frame.type == "ROOM_START") {
            group_.in_transfer_mode = true;
            group_.status_text = "Group Transfer Active (" + std::to_string(group_.members.size()) + " devices)";
        }
    } else if (frame.type == "ROOM_LEAVE") {
        std::string leaving_id = frame.fields.count("peer_id") ? frame.fields.at("peer_id") : "";
        std::string leaving_name = frame.fields.count("peer_name") ? frame.fields.at("peer_name") : "";
        bool rebroadcast = false;
        Frame state_frame{.type = "ROOM_STATE"};
        Callbacks cbs_copy;
        std::string toast_msg;
        {
            std::lock_guard<std::mutex> lk(mu_);
            cbs_copy = cbs_;
            if (!leaving_id.empty() && group_.active && group_.is_host) {
                // A member left the group: remove them from the host's member list and sync remaining peers
                auto it = std::remove_if(group_.members.begin(), group_.members.end(),
                                         [&](const PeerInfo& m) { return m.id == leaving_id; });
                if (it != group_.members.end()) {
                    if (leaving_name.empty()) leaving_name = it->name;
                    group_.members.erase(it, group_.members.end());
                    group_.status_text = group_.in_transfer_mode
                        ? ("Group Transfer Active (" + std::to_string(group_.members.size()) + " devices)")
                        : ("Lobby Open (" + std::to_string(group_.members.size()) + " devices)");
                    state_frame.fields["member_count"] = std::to_string(group_.members.size());
                    for (size_t i = 0; i < group_.members.size(); ++i) {
                        std::string k = std::to_string(i);
                        state_frame.fields["mid_" + k] = group_.members[i].id;
                        state_frame.fields["mname_" + k] = group_.members[i].name;
                        state_frame.fields["mos_" + k] = group_.members[i].os;
                        state_frame.fields["mhost_" + k] = group_.members[i].host;
                        state_frame.fields["mport_" + k] = std::to_string(group_.members[i].port);
                        state_frame.fields["mcolor_" + k] = std::to_string(group_.members[i].avatar_color);
                    }
                    rebroadcast = true;
                    toast_msg = (leaving_name.empty() ? "A device" : leaving_name) + " left the group";
                }
            } else {
                // Host closed the group
                group_ = GroupRoomSnapshot{};
                pending_joins_.clear();
                toast_msg = "Host closed the group";
            }
        }
        if (rebroadcast) {
            publish_group_mdns();
            broadcast_room_frame(state_frame);
        }
        if (!toast_msg.empty() && cbs_copy.on_toast) cbs_copy.on_toast(toast_msg);
    }
    notify_ui();
}

void TransferEngine::leave_group() {
    std::string grp_svc;
    bool was_host = false;
    std::string host_ip;
    uint16_t host_port = 0;
    std::string my_id, my_name, room_id;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!group_.active) return;
        was_host = group_.is_host;
        grp_svc = "grp_" + group_.room_id;
        room_id = group_.room_id;
        host_ip = group_.host.host;
        host_port = group_.host.port;
        my_id = device_id_;
        my_name = display_name_;
    }
    if (was_host) {
        (void)pixelzero::native::Mdns::unpublish(grp_svc);
        Frame leave{.type = "ROOM_LEAVE"};
        leave.fields["room_id"] = room_id;
        broadcast_room_frame(leave);
    } else if (!host_ip.empty() && host_port > 0) {
        // Notify host gracefully so the creator's lobby & other members remove this device immediately
        Frame leave{.type = "ROOM_LEAVE"};
        leave.fields["room_id"] = room_id;
        leave.fields["peer_id"] = my_id;
        leave.fields["peer_name"] = my_name;
        auto sock = tcp_connect_timeout(host_ip, host_port, 2000);
        if (sock.valid()) {
            (void)send_frame(sock.get(), leave);
        }
    }
    {
        std::lock_guard<std::mutex> lk(mu_);
        group_ = GroupRoomSnapshot{};
        pending_joins_.clear();
    }
    notify_ui();
}

void TransferEngine::send_files_to_group(const std::vector<std::string>& file_paths) {
    if (file_paths.empty()) return;
    std::vector<PeerInfo> targets;
    std::string rname;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!group_.active || !group_.in_transfer_mode) return;
        rname = group_.room_name;
        for (const auto& m : group_.members) {
            if (m.id != device_id_) targets.push_back(m);
        }
    }
    if (targets.empty()) {
        Callbacks cbs_copy;
        { std::lock_guard<std::mutex> lk(mu_); cbs_copy = cbs_; }
        if (cbs_copy.on_toast) cbs_copy.on_toast("No other members in group yet");
        return;
    }

    if (has_active_transfer()) return;
    if (send_thread_.joinable()) {
        send_thread_.join();
    }

    std::vector<TransferFileItem> items;
    uint64_t per_peer_bytes = 0;
    for (size_t i = 0; i < file_paths.size(); ++i) {
        std::error_code ec;
        fs::path p(file_paths[i]);
        if (!fs::is_regular_file(p, ec)) continue;
        uint64_t sz = fs::file_size(p, ec);
        if (ec) continue;
        TransferFileItem item{};
        item.file_id = std::to_string(i);
        item.name = p.filename().string();
        item.local_path = p.generic_string();
        item.size_bytes = sz;
        per_peer_bytes += sz;
        items.push_back(std::move(item));
    }
    if (items.empty()) return;

    Callbacks cbs_copy;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (session_.state == TransferState::Active || session_.state == TransferState::WaitingAccept) return;
        active_rx_.reset();
        cancel_flag_.store(false);
        session_ = TransferSessionSnapshot{};
        session_.session_id = random_id();
        session_.direction = TransferDirection::GroupBroadcast;
        session_.state = TransferState::Active;
        session_.peer.name = rname;
        session_.group_peers = targets;
        session_.files = items;
        session_.total_bytes = per_peer_bytes * targets.size();
        session_.status_message = "Broadcasting to " + std::to_string(targets.size()) + " members...";
        cbs_copy = cbs_;
    }

    if (cbs_copy.on_enter_transfer_screen) cbs_copy.on_enter_transfer_screen();
    notify_ui();

    send_thread_ = std::thread([this, targets = std::move(targets), items = std::move(items)]() mutable {
        PeerInfo dummy{};
        send_files_worker(dummy, std::move(items), true, std::move(targets));
    });
}

TransferSessionSnapshot TransferEngine::session_snapshot() const {
    std::lock_guard<std::mutex> lk(mu_);
    return session_;
}

GroupRoomSnapshot TransferEngine::group_snapshot() const {
    std::lock_guard<std::mutex> lk(mu_);
    return group_;
}

bool TransferEngine::has_active_transfer() const {
    std::lock_guard<std::mutex> lk(mu_);
    return session_.state == TransferState::Active || session_.state == TransferState::WaitingAccept;
}

void TransferEngine::notify_progress() {
    std::function<void()> fn;
    {
        std::lock_guard lk(mu_);
        const auto now = std::chrono::steady_clock::now();
        if (now < next_progress_) return;
        next_progress_ = now + std::chrono::milliseconds(100);
        fn = cbs_.on_state_changed;
    }
    if (fn) fn();
}

void TransferEngine::notify_ui() {
    std::function<void()> fn;
    {
        std::lock_guard<std::mutex> lk(mu_);
        fn = cbs_.on_state_changed;
    }
    if (fn) fn();
}

void TransferEngine::record_history(const std::string& filename, uint64_t size, const std::string& peer_name,
                                    const std::string& direction, const std::string& status, const std::string& saved_path) {
    HistoryEntry e{};
    e.id = random_id();
    e.filename = filename;
    e.size_bytes = size;
    e.peer_name = peer_name;
    e.direction = direction;
    e.status = status;
    e.saved_path = saved_path;
    e.timestamp = current_timestamp_str();

    std::function<void(const HistoryEntry&)> fn;
    {
        std::lock_guard<std::mutex> lk(mu_);
        fn = cbs_.on_history_entry;
    }
    if (fn) fn(e);
}

std::string TransferEngine::current_timestamp_str() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tm_buf{};
#if defined(_WIN32)
    localtime_s(&tm_buf, &t);
#else
    localtime_r(&t, &tm_buf);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%b %d, %H:%M", &tm_buf);
    return buf;
}

std::string TransferEngine::random_id() {
    static thread_local std::mt19937_64 rng{std::random_device{}()};
    static constexpr char kHex[] = "0123456789abcdef";
    uint64_t v = rng();
    std::string out(12, '0');
    for (int i = 0; i < 12; ++i) {
        out[static_cast<size_t>(i)] = kHex[(v >> (i * 4)) & 0xF];
    }
    return out;
}

} // namespace infinity::net
