#include "state/infinity_store.hpp"
#include "assets/app_logo_embedded.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>

namespace fs = std::filesystem;

namespace infinity {

std::string InfinityStore::generate_uuid_v4() {
    std::random_device rd;
    std::mt19937_64 gen(rd());
    std::uniform_int_distribution<uint64_t> dis;
    uint64_t a = dis(gen);
    uint64_t b = dis(gen);
    // Set RFC 4122 version 4 and variant 10xx bits
    a = (a & 0xFFFFFFFFFFFF0FFFULL) | 0x0000000000004000ULL;
    b = (b & 0x3FFFFFFFFFFFFFFFULL) | 0x8000000000000000ULL;
    char buf[40];
    std::snprintf(buf, sizeof(buf), "%08x-%04x-%04x-%04x-%012llx",
                  static_cast<uint32_t>(a >> 32),
                  static_cast<uint32_t>((a >> 16) & 0xFFFF),
                  static_cast<uint32_t>(a & 0xFFFF),
                  static_cast<uint32_t>(b >> 48),
                  static_cast<unsigned long long>(b & 0xFFFFFFFFFFFFULL));
    return buf;
}

InfinityStore::InfinityStore() {
    pixelzero::native::FileSystem::set_app_name("Infinity");
    // Resolve the default path before Preferences acquires the native module
    // mutex. Desktop app_data_dir() also needs that mutex to read the app name.
    const auto prefs = fs::path(pixelzero::native::FileSystem::app_data_dir()) / "prefs";
    std::error_code dir_error;
    fs::create_directories(prefs, dir_error);
    pixelzero::native::Preferences::configure_path((prefs / "preferences.tsv").generic_string());
    init_logo_file();

    auto dev = pixelzero::native::DeviceInfo::get();

    // Load or generate persistent UUID v4 stored in OS SecureStorage (DPAPI / Keystore / Keychain)
    auto sec = pixelzero::native::SecureStorage::read("infinity_device_uuid");
    if (sec.has_value() && !sec->empty()) {
        device_uuid_ = *sec;
    } else {
        device_uuid_ = pixelzero::native::Preferences::get_string("device_uuid").value_or("");
        if (device_uuid_.empty()) {
            device_uuid_ = generate_uuid_v4();
        }
        (void)pixelzero::native::SecureStorage::write("infinity_device_uuid", device_uuid_);
        (void)pixelzero::native::Preferences::set_string("device_uuid", device_uuid_);
    }

    user_name_ = pixelzero::native::Preferences::get_string("user_name").value_or("");
    avatar_color_ = static_cast<uint32_t>(
        pixelzero::native::Preferences::get_int("avatar_color").value_or(0x1ED760));
    if (pixelzero::compile_time_platform() == pixelzero::TargetPlatform::IOS) {
        // iOS rotates the sandbox container UUID on reinstall/update, so always resolve
        // Documents dynamically inside the active container (visible in Files app).
        save_dir_ = pixelzero::native::FileSystem::downloads_dir();
    } else {
        save_dir_ = pixelzero::native::Preferences::get_string("save_dir")
                        .value_or(pixelzero::native::FileSystem::downloads_dir());
        auto is_writable_dir = [](const std::string& d) -> bool {
            if (d.empty()) return false;
            std::error_code ec;
            fs::path p(d);
            if (!fs::exists(p, ec) && !fs::create_directories(p, ec)) return false;
            // Use an exclusive, automatically discarded file. A fixed probe
            // name could truncate an existing file in the selected directory.
            net::AtomicPartFile probe;
            return probe.open(p / ".infinity_write_probe");
        };
        if (!is_writable_dir(save_dir_)) {
            save_dir_ = pixelzero::native::FileSystem::downloads_dir();
            (void)pixelzero::native::Preferences::set_string("save_dir", save_dir_);
        }
    }
    parallel_streams_ = static_cast<int>(
        pixelzero::native::Preferences::get_int("parallel_streams").value_or(3));
    minimize_to_tray_on_close_ =
        pixelzero::native::Preferences::get_bool("minimize_to_tray_on_close").value_or(true);
    pixelzero::platform::SystemTray::set_minimize_to_tray_on_close(minimize_to_tray_on_close_);

    load_known_devices();
    load_history();

    engine_.configure_identity(device_uuid_, user_name_.empty() ? "Infinity User" : user_name_,
                               dev.os_name.empty() ? "Device" : dev.os_name, avatar_color_);
    engine_.configure_storage(save_dir_, parallel_streams_);

    engine_.set_callbacks({
        .on_state_changed = [this]() {
            // Sync discovered peers into known_devices table so user can manage permissions
            for (const auto& p : engine_.discovered_peers()) {
                record_known_device(p);
            }
            notify_listeners();
            pixelzero::Navigator::request_rebuild();
        },
        .on_incoming_offer = [this](const net::IncomingOffer& offer) {
            record_known_device(offer.sender);
            {
                std::lock_guard<std::mutex> lk(state_mu_);
                pending_offer_ = offer;
                has_offer_ = true;
            }
            // Also post a native OS notification in case the app is backgrounded/minimized
            (void)pixelzero::native::Notifications::show({
                .id = "infinity_offer_" + offer.offer_id,
                .title = "Incoming Transfer from " + offer.sender.name,
                .body = std::to_string(offer.files.size()) + " file(s) (" + net::format_bytes(offer.total_bytes) + ")"
            });
            notify_listeners();
            pixelzero::Navigator::request_rebuild();
        },
        .on_history_entry = [this](const net::HistoryEntry& entry) {
            {
                std::lock_guard<std::mutex> lk(state_mu_);
                history_.insert(history_.begin(), entry);
                if (history_.size() > 200) history_.resize(200);
                save_history_locked();
            }
            notify_listeners();
        },
        .on_toast = [](const std::string& msg) {
            pixelzero::showToast(msg, pixelzero::Icons.info, pixelzero::Color::from_rgb(0x1ED760));
        },
        .on_enter_transfer_screen = [this]() {
            back_warn_count_ = 0;
            in_transfer_view_.store(true);
            notify_listeners();
            pixelzero::Navigator::request_rebuild();
        },
        .is_peer_trusted = [this](const std::string& peer_uuid) {
            return is_device_trusted(peer_uuid);
        },
        .on_peer_seen = [this](const net::PeerInfo& peer) {
            record_known_device(peer);
        }
    });

    if (is_profile_configured()) {
        engine_.start_discovery();
        engine_.start_receiving();
    }
}

InfinityStore::~InfinityStore() {
    shutdown();
}

void InfinityStore::shutdown() {
    pixelzero::Navigator::clear_back_intercept();
    engine_.shutdown();
}

void InfinityStore::init_logo_file() {
    std::error_code ec;
    auto path = fs::path(pixelzero::native::FileSystem::app_cache_dir()) / "infinity_logo.png";
    fs::create_directories(path.parent_path(), ec);
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (ofs) {
        ofs.write(reinterpret_cast<const char*>(assets::kAppLogoPng),
                  static_cast<std::streamsize>(assets::kAppLogoPngSize));
        ofs.close();
        logo_path_ = path.generic_string();
    }
}

bool InfinityStore::is_profile_configured() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    return !user_name_.empty();
}

std::string InfinityStore::device_uuid() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    return device_uuid_;
}

std::string InfinityStore::user_name() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    return user_name_;
}

uint32_t InfinityStore::avatar_color() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    return avatar_color_;
}

std::string InfinityStore::device_os() const {
    auto d = pixelzero::native::DeviceInfo::get();
    return d.os_name.empty() ? "Device" : d.os_name;
}

std::string InfinityStore::save_dir() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    return save_dir_;
}

int InfinityStore::parallel_streams() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    return parallel_streams_;
}

bool InfinityStore::minimize_to_tray_on_close() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    return minimize_to_tray_on_close_;
}

void InfinityStore::set_minimize_to_tray_on_close(bool enabled) {
    {
        std::lock_guard<std::mutex> lk(state_mu_);
        minimize_to_tray_on_close_ = enabled;
    }
    (void)pixelzero::native::Preferences::set_bool("minimize_to_tray_on_close", enabled);
    pixelzero::platform::SystemTray::set_minimize_to_tray_on_close(enabled);
    notify_listeners();
}

void InfinityStore::save_profile(const std::string& name, uint32_t color) {
    std::string trimmed = name;
    while (!trimmed.empty() && std::isspace(static_cast<unsigned char>(trimmed.front()))) trimmed.erase(trimmed.begin());
    while (!trimmed.empty() && std::isspace(static_cast<unsigned char>(trimmed.back()))) trimmed.pop_back();
    if (trimmed.empty()) return;

    {
        std::lock_guard<std::mutex> lk(state_mu_);
        user_name_ = trimmed;
        avatar_color_ = color;
    }
    (void)pixelzero::native::Preferences::set_string("user_name", trimmed);
    (void)pixelzero::native::Preferences::set_int("avatar_color", static_cast<int64_t>(color));
    engine_.configure_identity(device_uuid_, trimmed, device_os(), color);
    engine_.start_discovery();
    engine_.start_receiving();
    notify_listeners();
}

void InfinityStore::set_save_dir(const std::string& dir) {
    if (dir.empty()) return;
    {
        std::lock_guard<std::mutex> lk(state_mu_);
        save_dir_ = dir;
    }
    (void)pixelzero::native::Preferences::set_string("save_dir", dir);
    engine_.configure_storage(dir, parallel_streams_);
    notify_listeners();
}

void InfinityStore::set_parallel_streams(int count) {
    count = std::clamp(count, 1, 4);
    {
        std::lock_guard<std::mutex> lk(state_mu_);
        parallel_streams_ = count;
    }
    (void)pixelzero::native::Preferences::set_int("parallel_streams", count);
    engine_.configure_storage(save_dir_, count);
    notify_listeners();
}

void InfinityStore::set_active_tab(NavTab tab) {
    if (active_tab_ == tab) return;
    active_tab_ = tab;
    if (tab == NavTab::Send || tab == NavTab::Group || tab == NavTab::Devices) {
        engine_.start_discovery();
    }
    notify_listeners();
}

std::vector<KnownDevice> InfinityStore::known_devices() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    std::vector<KnownDevice> out;
    out.reserve(known_devices_.size());
    for (const auto& [_, d] : known_devices_) out.push_back(d);
    std::sort(out.begin(), out.end(), [](const KnownDevice& a, const KnownDevice& b) {
        if (a.always_allow != b.always_allow) return a.always_allow > b.always_allow;
        return a.name < b.name;
    });
    return out;
}

bool InfinityStore::is_device_trusted(const std::string& uuid) const {
    std::lock_guard<std::mutex> lk(state_mu_);
    auto it = known_devices_.find(uuid);
    return it != known_devices_.end() && it->second.always_allow;
}

void InfinityStore::record_known_device(const net::PeerInfo& peer) {
    if (peer.id.empty() || peer.id == device_uuid_) return;
    bool changed = false;
    {
        std::lock_guard<std::mutex> lk(state_mu_);
        auto& d = known_devices_[peer.id];
        if (d.uuid.empty() || d.name != peer.name || d.last_ip != peer.host || d.os != peer.os) {
            d.uuid = peer.id;
            d.name = peer.name;
            d.os = peer.os;
            d.last_ip = peer.host;
            d.avatar_color = peer.avatar_color;
            changed = true;
            save_known_devices_locked();
        }
    }
    (void)changed;
}

void InfinityStore::set_device_always_allow(const std::string& uuid, bool allow) {
    {
        std::lock_guard<std::mutex> lk(state_mu_);
        auto it = known_devices_.find(uuid);
        if (it == known_devices_.end()) return;
        it->second.always_allow = allow;
        save_known_devices_locked();
    }
    notify_listeners();
}

void InfinityStore::remove_known_device(const std::string& uuid) {
    {
        std::lock_guard<std::mutex> lk(state_mu_);
        known_devices_.erase(uuid);
        save_known_devices_locked();
    }
    notify_listeners();
}

std::vector<net::HistoryEntry> InfinityStore::history() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    return history_;
}

std::vector<std::string> InfinityStore::staged_files() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    return staged_files_;
}

void InfinityStore::set_staged_files(const std::vector<std::string>& paths) {
    {
        std::lock_guard<std::mutex> lk(state_mu_);
        staged_files_ = paths;
    }
    notify_listeners();
}

void InfinityStore::clear_staged_files() {
    {
        std::lock_guard<std::mutex> lk(state_mu_);
        staged_files_.clear();
    }
    notify_listeners();
}

void InfinityStore::clear_history() {
    {
        std::lock_guard<std::mutex> lk(state_mu_);
        history_.clear();
        save_history_locked();
    }
    notify_listeners();
}

bool InfinityStore::has_pending_offer() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    return has_offer_;
}

net::IncomingOffer InfinityStore::pending_offer() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    return pending_offer_;
}

void InfinityStore::accept_pending_offer() {
    std::string oid;
    {
        std::lock_guard<std::mutex> lk(state_mu_);
        if (!has_offer_) return;
        oid = pending_offer_.offer_id;
        has_offer_ = false;
    }
    engine_.respond_to_offer(oid, true);
    notify_listeners();
}

void InfinityStore::decline_pending_offer() {
    std::string oid;
    {
        std::lock_guard<std::mutex> lk(state_mu_);
        if (!has_offer_) return;
        oid = pending_offer_.offer_id;
        has_offer_ = false;
    }
    engine_.respond_to_offer(oid, false);
    pixelzero::showToast("Transfer declined", pixelzero::Icons.close, pixelzero::Color::from_rgb(0xFF453A));
    notify_listeners();
}

void InfinityStore::leave_transfer_view() {
    pixelzero::Navigator::clear_back_intercept();
    back_warn_count_ = 0;
    in_transfer_view_.store(false);
    notify_listeners();
    pixelzero::Navigator::request_rebuild();
}

bool InfinityStore::handle_transfer_back_press() {
    if (!engine_.has_active_transfer()) {
        leave_transfer_view();
        return true;
    }
    auto now = std::chrono::steady_clock::now();
    float dt = std::chrono::duration<float>(now - last_back_warn_).count();
    if (back_warn_count_ > 0 && dt <= 3.0f) {
        confirm_cancel_and_leave_transfer();
        return true;
    }
    back_warn_count_ = 1;
    last_back_warn_ = now;
    pixelzero::showToast("Backing out will disrupt the transfer. Press back again to cancel.",
                         pixelzero::Icons.alert_triangle, pixelzero::Color::from_rgb(0xFF9F0A));
    return true;
}

void InfinityStore::confirm_cancel_and_leave_transfer() {
    engine_.cancel_active_transfer();
    leave_transfer_view();
}

void InfinityStore::load_known_devices() {
    auto path = fs::path(pixelzero::native::FileSystem::app_data_dir()) / "known_devices.tsv";
    std::ifstream ifs(path);
    if (!ifs) return;
    std::string line;
    while (std::getline(ifs, line)) {
        std::vector<std::string> cols;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, '\t')) cols.push_back(item);
        if (cols.size() >= 6) {
            KnownDevice d{};
            d.uuid = cols[0];
            d.name = cols[1];
            d.os = cols[2];
            d.last_ip = cols[3];
            try { d.avatar_color = static_cast<uint32_t>(std::stoul(cols[4])); } catch (...) {}
            d.always_allow = (cols[5] == "1");
            known_devices_[d.uuid] = std::move(d);
        }
    }
}

void InfinityStore::save_known_devices_locked() {
    auto path = fs::path(pixelzero::native::FileSystem::app_data_dir()) / "known_devices.tsv";
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs) return;
    for (const auto& [_, d] : known_devices_) {
        ofs << d.uuid << '\t' << d.name << '\t' << d.os << '\t'
            << d.last_ip << '\t' << d.avatar_color << '\t' << (d.always_allow ? "1" : "0") << '\n';
    }
}

void InfinityStore::load_history() {
    auto path = fs::path(pixelzero::native::FileSystem::app_data_dir()) / "history.tsv";
    std::ifstream ifs(path);
    if (!ifs) return;
    std::string line;
    while (std::getline(ifs, line)) {
        std::vector<std::string> cols;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, '\t')) cols.push_back(item);
        if (cols.size() >= 7) {
            net::HistoryEntry e{};
            e.id = cols[0];
            e.filename = cols[1];
            try { e.size_bytes = std::stoull(cols[2]); } catch (...) {}
            e.peer_name = cols[3];
            e.direction = cols[4];
            e.status = cols[5];
            e.timestamp = cols[6];
            if (cols.size() >= 8) e.saved_path = cols[7];
            history_.push_back(std::move(e));
        }
    }
}

void InfinityStore::save_history_locked() {
    auto path = fs::path(pixelzero::native::FileSystem::app_data_dir()) / "history.tsv";
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs) return;
    for (const auto& e : history_) {
        ofs << e.id << '\t' << e.filename << '\t' << e.size_bytes << '\t'
            << e.peer_name << '\t' << e.direction << '\t' << e.status << '\t'
            << e.timestamp << '\t' << e.saved_path << '\n';
    }
}

} // namespace infinity
