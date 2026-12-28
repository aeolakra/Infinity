#pragma once

#include "net/transfer_engine.hpp"

#include <pixelzero/base.hpp>
#include <pixelzero/foundation/platform/native_modules.hpp>

#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace infinity {

enum class NavTab : int {
    Receive = 0,
    Send = 1,
    Group = 2,
    Devices = 3,
    History = 4,
    Settings = 5
};

struct KnownDevice {
    std::string uuid;
    std::string name;
    std::string os;
    std::string last_ip;
    uint32_t avatar_color = 0x1ED760;
    bool always_allow = false;
};

class InfinityStore : public pixelzero::ChangeNotifier {
public:
    InfinityStore();
    ~InfinityStore() override;
    void shutdown();

    // Onboarding & Profile
    [[nodiscard]] bool is_profile_configured() const;
    [[nodiscard]] std::string device_uuid() const;
    [[nodiscard]] std::string user_name() const;
    [[nodiscard]] uint32_t avatar_color() const;
    [[nodiscard]] std::string device_os() const;
    [[nodiscard]] std::string save_dir() const;
    [[nodiscard]] int parallel_streams() const;
    [[nodiscard]] bool minimize_to_tray_on_close() const;
    [[nodiscard]] std::string logo_path() const { return logo_path_; }

    void save_profile(const std::string& name, uint32_t color);
    void set_save_dir(const std::string& dir);
    void set_parallel_streams(int count);
    void set_minimize_to_tray_on_close(bool enabled);

    // Navigation & UI state
    [[nodiscard]] NavTab active_tab() const { return active_tab_; }
    void set_active_tab(NavTab tab);

    // Manual IP connect & Group name drafts
    std::string manual_ip_draft;
    std::string group_name_draft;

    // Staged files from Drag-and-Drop or OS Share Sheet
    [[nodiscard]] std::vector<std::string> staged_files() const;
    void set_staged_files(const std::vector<std::string>& paths);
    void clear_staged_files();

    // Transfer Engine passthrough
    net::TransferEngine& engine() { return engine_; }
    const net::TransferEngine& engine() const { return engine_; }

    // Known Devices & Trust Permissions (UUID-based Always Allow)
    [[nodiscard]] std::vector<KnownDevice> known_devices() const;
    [[nodiscard]] bool is_device_trusted(const std::string& uuid) const;
    void record_known_device(const net::PeerInfo& peer);
    void set_device_always_allow(const std::string& uuid, bool allow);
    void remove_known_device(const std::string& uuid);

    // History persistence
    [[nodiscard]] std::vector<net::HistoryEntry> history() const;
    void clear_history();

    // Pending incoming offer (triggers modal)
    [[nodiscard]] bool has_pending_offer() const;
    [[nodiscard]] net::IncomingOffer pending_offer() const;
    void accept_pending_offer();
    void decline_pending_offer();

    // Active Transfer View & Back Guard (100% thread-safe)
    [[nodiscard]] bool in_transfer_view() const noexcept { return in_transfer_view_.load(); }
    void leave_transfer_view();
    bool handle_transfer_back_press();
    void confirm_cancel_and_leave_transfer();

private:
    static std::string generate_uuid_v4();
    void init_logo_file();
    void load_history();
    void save_history_locked();
    void load_known_devices();
    void save_known_devices_locked();

    net::TransferEngine engine_;
    mutable std::mutex state_mu_;
    std::string device_uuid_;
    std::string user_name_;
    uint32_t avatar_color_ = 0x1ED760;
    std::string save_dir_;
    int parallel_streams_ = 3;
    bool minimize_to_tray_on_close_ = true;
    std::string logo_path_;

    NavTab active_tab_ = NavTab::Receive;

    std::unordered_map<std::string, KnownDevice> known_devices_;
    std::vector<net::HistoryEntry> history_;
    bool has_offer_ = false;
    net::IncomingOffer pending_offer_{};

    std::atomic<bool> in_transfer_view_{false};
    int back_warn_count_ = 0;
    std::chrono::steady_clock::time_point last_back_warn_{};
    std::vector<std::string> staged_files_;
};

} // namespace infinity
