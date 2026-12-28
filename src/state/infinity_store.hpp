#pragma once

#include "net/transfer_engine.hpp"

#include <pixelzero/base.hpp>
#include <pixelzero/foundation/platform/native_modules.hpp>

#include <mutex>
#include <string>
#include <vector>

namespace infinity {

enum class NavTab : int {
    Receive = 0,
    Send = 1,
    History = 2,
    Devices = 3,
    Settings = 4
};

class InfinityStore : public pixelzero::ChangeNotifier {
public:
    InfinityStore();
    ~InfinityStore() override;

    // Onboarding & Profile
    [[nodiscard]] bool is_profile_configured() const;
    [[nodiscard]] std::string user_name() const;
    [[nodiscard]] uint32_t avatar_color() const;
    [[nodiscard]] std::string device_os() const;
    [[nodiscard]] std::string save_dir() const;
    [[nodiscard]] int parallel_streams() const;
    [[nodiscard]] std::string logo_path() const { return logo_path_; }

    void save_profile(const std::string& name, uint32_t color);
    void set_save_dir(const std::string& dir);
    void set_parallel_streams(int count);

    // Navigation & UI state
    [[nodiscard]] NavTab active_tab() const { return active_tab_; }
    void set_active_tab(NavTab tab);
    [[nodiscard]] int devices_subtab() const { return devices_subtab_; } // 0 = Nearby, 1 = Groups
    void set_devices_subtab(int idx);

    // Manual IP connect draft & Selected files draft
    std::string manual_ip_draft;
    std::string group_name_draft;
    std::vector<std::string> pending_send_files;

    // Transfer Engine passthrough
    net::TransferEngine& engine() { return engine_; }
    const net::TransferEngine& engine() const { return engine_; }

    // History persistence
    [[nodiscard]] std::vector<net::HistoryEntry> history() const;
    void clear_history();

    // Pending incoming offer (triggers modal)
    [[nodiscard]] bool has_pending_offer() const;
    [[nodiscard]] net::IncomingOffer pending_offer() const;
    void accept_pending_offer();
    void decline_pending_offer();

    // Active Transfer Back Guard (returns true if back was intercepted)
    bool handle_transfer_back_press();
    void confirm_cancel_and_leave_transfer();

private:
    void init_logo_file();
    void load_history();
    void save_history_locked();

    net::TransferEngine engine_;
    mutable std::mutex state_mu_;
    std::string device_id_;
    std::string user_name_;
    uint32_t avatar_color_ = 0x00E5FF;
    std::string save_dir_;
    int parallel_streams_ = 3;
    std::string logo_path_;

    NavTab active_tab_ = NavTab::Receive;
    int devices_subtab_ = 0;

    std::vector<net::HistoryEntry> history_;
    bool has_offer_ = false;
    net::IncomingOffer pending_offer_{};

    int back_warn_count_ = 0;
    std::chrono::steady_clock::time_point last_back_warn_{};
};

} // namespace infinity
