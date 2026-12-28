#include "state/infinity_store.hpp"
#include "assets/app_logo_embedded.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace infinity {

InfinityStore::InfinityStore() {
    pixelzero::native::FileSystem::set_app_name("Infinity");
    init_logo_file();

    auto dev = pixelzero::native::DeviceInfo::get();
    device_id_ = pixelzero::native::Preferences::get_string("device_id").value_or("");
    if (device_id_.empty()) {
        device_id_ = "dev_" + std::to_string(std::hash<std::string>{}(
            dev.os_name + dev.device_model + std::to_string(
                std::chrono::steady_clock::now().time_since_epoch().count())) & 0xFFFFFFu);
        (void)pixelzero::native::Preferences::set_string("device_id", device_id_);
    }

    user_name_ = pixelzero::native::Preferences::get_string("user_name").value_or("");
    avatar_color_ = static_cast<uint32_t>(
        pixelzero::native::Preferences::get_int("avatar_color").value_or(0x00E5FF));
    save_dir_ = pixelzero::native::Preferences::get_string("save_dir")
                    .value_or(pixelzero::native::FileSystem::downloads_dir());
    parallel_streams_ = static_cast<int>(
        pixelzero::native::Preferences::get_int("parallel_streams").value_or(3));

    load_history();

    engine_.configure_identity(device_id_, user_name_.empty() ? "Infinity User" : user_name_,
                               dev.os_name.empty() ? "Device" : dev.os_name, avatar_color_);
    engine_.configure_storage(save_dir_, parallel_streams_);

    engine_.set_callbacks({
        .on_state_changed = [this]() {
            notify_listeners();
            pixelzero::Navigator::request_rebuild();
        },
        .on_incoming_offer = [this](const net::IncomingOffer& offer) {
            {
                std::lock_guard<std::mutex> lk(state_mu_);
                pending_offer_ = offer;
                has_offer_ = true;
            }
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
            pixelzero::showToast(msg, pixelzero::Icons.info, pixelzero::Color::from_rgb(0x00E5FF));
        },
        .on_enter_transfer_screen = [this]() {
            back_warn_count_ = 0;
            if (pixelzero::Navigator::current_route() != "/transfer") {
                pixelzero::Navigator::push("/transfer");
            }
        }
    });

    if (is_profile_configured()) {
        engine_.start_discovery();
        engine_.start_receiving();
    }
}

InfinityStore::~InfinityStore() {
    pixelzero::Navigator::clear_back_intercept();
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
    engine_.configure_identity(device_id_, trimmed, device_os(), color);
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
    if (tab == NavTab::Send || tab == NavTab::Devices) {
        engine_.start_discovery();
    }
    pixelzero::Navigator::trigger_tab_transition();
    notify_listeners();
}

void InfinityStore::set_devices_subtab(int idx) {
    devices_subtab_ = (idx == 1) ? 1 : 0;
    notify_listeners();
}

std::vector<net::HistoryEntry> InfinityStore::history() const {
    std::lock_guard<std::mutex> lk(state_mu_);
    return history_;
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

bool InfinityStore::handle_transfer_back_press() {
    if (!engine_.has_active_transfer()) {
        pixelzero::Navigator::clear_back_intercept();
        return false; // Allow normal pop once completed/cancelled/declined
    }
    auto now = std::chrono::steady_clock::now();
    float dt = std::chrono::duration<float>(now - last_back_warn_).count();
    if (back_warn_count_ > 0 && dt <= 3.0f) {
        if (back_warn_count_ >= 1) {
            confirm_cancel_and_leave_transfer();
            return true;
        }
    }
    back_warn_count_ = 1;
    last_back_warn_ = now;
    pixelzero::showToast("Backing out will disrupt the transfer. Press back again to cancel.",
                         pixelzero::Icons.alert_triangle, pixelzero::Color::from_rgb(0xFF9F0A));
    return true;
}

void InfinityStore::confirm_cancel_and_leave_transfer() {
    engine_.cancel_active_transfer();
    pixelzero::Navigator::clear_back_intercept();
    back_warn_count_ = 0;
    if (pixelzero::Navigator::current_route() == "/transfer") {
        pixelzero::Navigator::pop();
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
