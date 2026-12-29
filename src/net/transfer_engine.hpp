#pragma once

#include "net/infinity_proto.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace infinity::net {

struct PeerInfo {
    std::string id;
    std::string name;
    std::string os;
    std::string host;
    uint16_t port = 53317;
    uint32_t avatar_color = 0x00E5FF;
    bool is_group = false;
    std::string room_id;
    std::string room_name;
    int member_count = 1;
    std::string room_state; // "lobby" or "active"
};

struct TransferFileItem {
    std::string file_id;
    std::string name;
    std::string local_path;
    uint64_t size_bytes = 0;
    uint64_t transferred_bytes = 0;
    std::string status = "Queued"; // Queued, Transferring, Done, Cancelled, Failed
};

enum class TransferDirection : uint8_t { Sending = 0, Receiving, GroupBroadcast };
enum class TransferState : uint8_t { Idle = 0, WaitingAccept, Active, Completed, Declined, Cancelled, Failed };

struct TransferSessionSnapshot {
    std::string session_id;
    TransferDirection direction = TransferDirection::Sending;
    TransferState state = TransferState::Idle;
    PeerInfo peer{};
    std::vector<PeerInfo> group_peers{};
    std::vector<TransferFileItem> files{};
    uint64_t total_bytes = 0;
    uint64_t transferred_bytes = 0;
    double speed_bps = 0.0;
    std::string status_message;
};

struct IncomingOffer {
    std::string offer_id;
    PeerInfo sender{};
    std::vector<TransferFileItem> files{};
    uint64_t total_bytes = 0;
    bool is_group_transfer = false;
};

struct GroupJoinRequest {
    std::string req_id;
    PeerInfo peer{};
};

struct GroupRoomSnapshot {
    bool active = false;
    bool is_host = false;
    bool in_transfer_mode = false;
    std::string room_id;
    std::string room_name;
    PeerInfo host{};
    std::vector<PeerInfo> members{};
    std::vector<GroupJoinRequest> pending_requests{};
    std::string status_text;
};

struct HistoryEntry {
    std::string id;
    std::string filename;
    uint64_t size_bytes = 0;
    std::string peer_name;
    std::string direction; // "Sent" or "Received"
    std::string status;    // "Completed", "Declined", "Cancelled", "Failed"
    std::string saved_path;
    std::string timestamp;
};

class TransferEngine {
public:
    struct Callbacks {
        std::function<void()> on_state_changed;
        std::function<void(const IncomingOffer&)> on_incoming_offer;
        std::function<void(const HistoryEntry&)> on_history_entry;
        std::function<void(const std::string&)> on_toast;
        std::function<void()> on_enter_transfer_screen;
        std::function<bool(const std::string& peer_uuid)> is_peer_trusted;
        std::function<void(const PeerInfo& peer)> on_peer_seen;
    };

    TransferEngine();
    ~TransferEngine();
    void shutdown();

    void set_callbacks(Callbacks cbs);
    void configure_identity(const std::string& device_id,
                            const std::string& display_name,
                            const std::string& os_name,
                            uint32_t avatar_color);
    void configure_storage(const std::string& save_dir, int parallel_streams);

    // Receive Mode (starts TCP server + mDNS publish)
    bool start_receiving();
    void stop_receiving();
    [[nodiscard]] bool is_receiving() const noexcept { return receiving_.load(); }
    [[nodiscard]] uint16_t listen_port() const noexcept { return listen_port_.load(); }
    [[nodiscard]] std::string local_ip() const;

    // Peer Discovery (Send & Devices tabs)
    void start_discovery();
    void stop_discovery();
    [[nodiscard]] std::vector<PeerInfo> discovered_peers() const;
    [[nodiscard]] std::vector<PeerInfo> discovered_groups() const;

    // 1-to-1 Transfer Actions
    void respond_to_offer(const std::string& offer_id, bool accept);
    void send_files_to_peer(const PeerInfo& peer, const std::vector<std::string>& file_paths);
    void cancel_active_transfer();

    // Group Sharing Mode
    bool create_group(const std::string& room_name);
    void respond_to_join_request(const std::string& req_id, bool accept);
    void start_group_transfer_mode();
    void join_group(const PeerInfo& group_peer);
    void leave_group();
    void send_files_to_group(const std::vector<std::string>& file_paths);

    // Snapshots for UI
    [[nodiscard]] TransferSessionSnapshot session_snapshot() const;
    [[nodiscard]] GroupRoomSnapshot group_snapshot() const;
    [[nodiscard]] bool has_active_transfer() const;

private:
    struct PendingOfferContext {
        IncomingOffer offer;
        std::mutex mu;
        std::condition_variable cv;
        int decision = 0; // 0 = waiting, 1 = accept, -1 = decline
    };

    struct PendingJoinContext {
        GroupJoinRequest req;
        std::mutex mu;
        std::condition_variable cv;
        int decision = 0; // 0 = waiting, 1 = accept, -1 = reject
    };

    struct ActiveReceiveSession {
        std::string session_id;
        PeerInfo sender;
        std::string save_dir;
        std::atomic<bool> cancelled{false};
        std::atomic<int> remaining_files{0};
        const std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
        std::unordered_map<std::string, size_t> file_index_by_id;
    };

    void accept_loop();
    void handle_incoming_connection(UniqueSocket& sock, std::string peer_ip);
    void handle_offer_connection(UniqueSocket& sock, const Frame& first_frame, const std::string& peer_ip);
    void handle_data_connection(UniqueSocket& sock, const Frame& first_frame, const std::string& peer_ip);
    void handle_group_join_connection(UniqueSocket& sock, const Frame& first_frame, const std::string& peer_ip);
    void handle_group_control_connection(UniqueSocket& sock, const Frame& first_frame);

    void send_files_worker(PeerInfo target, std::vector<TransferFileItem> files, bool is_group,
                           std::vector<PeerInfo> group_targets);
    bool transfer_batch_to_single_peer(const PeerInfo& target,
                                       const std::vector<TransferFileItem>& files,
                                       bool auto_accept_group,
                                       uint64_t& shared_transferred,
                                       std::chrono::steady_clock::time_point start_tp);

    void publish_receive_mdns();
    void publish_group_mdns();
    void broadcast_room_frame(const Frame& frame);
    void notify_ui();
    void notify_progress();
    std::chrono::steady_clock::time_point next_progress_{};
    void record_history(const std::string& filename, uint64_t size, const std::string& peer_name,
                        const std::string& direction, const std::string& status, const std::string& saved_path);
    static std::string current_timestamp_str();
    static std::string random_id();

    Callbacks cbs_{};
    mutable std::mutex mu_;

    // Identity & config
    std::string device_id_;
    std::string display_name_ = "Infinity Device";
    std::string os_name_ = "Desktop";
    uint32_t avatar_color_ = 0x00E5FF;
    std::string save_dir_;
    int parallel_streams_ = 3;

    // Server
    std::atomic<bool> receiving_{false};
    std::atomic<uint16_t> listen_port_{53317};
    UniqueSocket server_sock_;
    std::thread accept_thread_;
    std::future<void> join_worker_;
    std::mutex join_mu_;
    UniqueSocket join_socket_;

    // Discovery
    std::atomic<bool> browsing_{false};
    std::unordered_map<std::string, PeerInfo> peers_;
    std::unordered_map<std::string, PeerInfo> groups_;

    // Active Transfer Session
    TransferSessionSnapshot session_{};
    std::atomic<bool> cancel_flag_{false};
    std::shared_ptr<ActiveReceiveSession> active_rx_;
    std::unordered_map<std::string, std::shared_ptr<PendingOfferContext>> pending_offers_;
    std::thread send_thread_;

    // Group Room State
    GroupRoomSnapshot group_{};
    std::unordered_map<std::string, std::shared_ptr<PendingJoinContext>> pending_joins_;
};

} // namespace infinity::net
