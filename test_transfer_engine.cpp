// Desktop integration test. Link with Infinity's two net sources and the
// Pixel0 desktop runtime, with assertions enabled. Uses disposable files only.
#ifdef NDEBUG
#error "Run the transfer test with assertions enabled"
#endif
#include "net/transfer_engine.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <random>
#include <set>

namespace fs = std::filesystem;
using namespace infinity::net;
using namespace std::chrono_literals;

static void wait_until(auto ready) {
    for (int i = 0; i < 1000 && !ready(); ++i) std::this_thread::sleep_for(5ms);
    assert(ready());
}

int main() {
    const auto root = fs::temp_directory_path() / ("infinity-test-" + std::to_string(std::random_device{}()));
    assert(fs::create_directory(root));
    const auto out = root / "out";
    fs::create_directory(out);
    std::ofstream(out / "same.bin") << "original";
    std::vector<std::string> files;
    for (int i = 0; i < 8; ++i) {
        auto dir = root / std::to_string(i);
        fs::create_directory(dir);
        auto path = dir / "same.bin";
        std::ofstream(path, std::ios::binary) << std::string(i * 131073, 'A' + i);
        files.push_back(path.string());
    }

    std::atomic<int> completed{0};
    std::atomic<bool> accept{true};
    TransferEngine receiver, sender;
    receiver.configure_storage(out.string(), 4);
    sender.configure_storage("", 4);
    sender.configure_identity("local-test", "Test sender", "Desktop", 0x1ed760);
    receiver.set_callbacks({
        .on_incoming_offer = [&](const IncomingOffer& offer) {
            receiver.respond_to_offer(offer.offer_id, accept && offer.sender.host == "127.0.0.1" &&
                offer.sender.id == "local-test");
        },
        .on_history_entry = [&](const HistoryEntry& e) {
            if (e.status == "Completed") {
                assert(fs::file_size(e.saved_path) == e.size_bytes);
                ++completed;
            }
        }
    });
    assert(receiver.start_receiving());
    const PeerInfo peer{.name = "Loopback", .host = "127.0.0.1", .port = receiver.listen_port()};
    sender.send_files_to_peer(peer, files);
    wait_until([&] { return !sender.has_active_transfer() && completed == 8; });
    assert(sender.session_snapshot().state == TransferState::Completed);
    const auto snapshot = receiver.session_snapshot();
    assert(snapshot.state == TransferState::Completed && snapshot.files.size() == files.size());
    assert(snapshot.transferred_bytes == snapshot.total_bytes);
    std::set<std::string> paths;
    for (size_t i = 0; i < files.size(); ++i) {
        const auto& f = snapshot.files[i];
        assert(f.status == "Done" && paths.insert(f.local_path).second);
        std::ifstream stream(f.local_path, std::ios::binary);
        assert(stream);
        std::string data{std::istreambuf_iterator<char>(stream), {}};
        assert(data == std::string(i * 131073, 'A' + i));
    }
    std::string original;
    std::ifstream(out / "same.bin") >> original;
    assert(original == "original");
    accept = false;
    sender.send_files_to_peer(peer, files);
    wait_until([&] { return !sender.has_active_transfer(); });
    assert(sender.session_snapshot().state == TransferState::Declined);
    assert(sender.session_snapshot().files.front().status == "Declined");

    accept = true;
    auto connect = [&] {
        auto socket = tcp_connect_timeout(peer.host, peer.port, 2000);
        assert(socket.valid());
        set_socket_io_timeouts(socket.get(), 2000);
        return socket;
    };
    auto offer = [&] {
        auto control = connect();
        assert(send_frame(control.get(), {"OFFER", {{"session_id","test"}, {"sender_id","local-test"},
            {"file_count","1"}, {"fid_0","0"}, {"fname_0","expected"}, {"fsize_0","5"}}}));
        Frame response;
        assert(recv_frame(control.get(), response) && response.type == "ACCEPT");
        return control;
    };
    auto data = [&](const char* name) {
        auto stream = connect();
        assert(send_frame(stream.get(), {"DATA", {{"session_id","test"}}}));
        assert(send_frame(stream.get(), {"FILE_HDR", {{"file_id","0"}, {"name",name}, {"size","5"}}}));
        return stream;
    };
    {
        auto control = offer();
        auto mismatch = data("different");
        Frame response;
        assert(!recv_frame(mismatch.get(), response));
        assert(!fs::exists(out / "different"));
        auto stream = data("expected");
        assert(send_all(stream.get(), "abc", 3));
        stream.reset();
        wait_until([&] { return receiver.session_snapshot().state == TransferState::Failed; });
        assert(!fs::exists(out / "expected"));
    }
    {
        auto control = offer();
        auto stream = data("expected");
        wait_until([&] { return receiver.session_snapshot().files.front().status == "Transferring"; });
        auto busy = connect();
        assert(send_frame(busy.get(), {"OFFER", {{"session_id","other"}, {"sender_id","local-test"},
            {"file_count","1"}, {"fid_0","1"}, {"fname_0","other"}, {"fsize_0","1"}}}));
        Frame response;
        assert(recv_frame(busy.get(), response) && response.type == "DECLINE");
        assert(send_frame(control.get(), {"CANCEL"}));
        wait_until([&] { return receiver.session_snapshot().state == TransferState::Cancelled; });
        auto silent = connect();
        std::this_thread::sleep_for(50ms);
        const auto start = std::chrono::steady_clock::now();
        receiver.shutdown();
        assert(std::chrono::steady_clock::now() - start < 3s);
    }
    for (const auto& entry : fs::directory_iterator(out))
        assert(entry.path().filename() == "same.bin" || paths.contains(entry.path().string()));
    fs::remove_all(root);
    std::cout << "PASS  parallel, decline, offer matching, interrupted file, busy, cancel, shutdown\n";
}
