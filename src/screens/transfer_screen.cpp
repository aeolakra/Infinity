#include "screens/transfer_screen.hpp"
#include "screens/ui_theme.hpp"

#include <algorithm>

namespace infinity {

using namespace pixelzero;
using namespace infinity::ui;

Widget build_transfer_screen(InfinityStore& store) {
    auto snap = store.engine().session_snapshot();
    Color accent = accent_of(store.avatar_color());
    Color on_acc = on_accent_of(store.avatar_color());
    bool is_active = (snap.state == net::TransferState::Active ||
                      snap.state == net::TransferState::WaitingAccept);

    if (is_active) {
        Navigator::set_back_intercept([&store]() {
            return store.handle_transfer_back_press();
        });
    } else {
        Navigator::clear_back_intercept();
    }

    float progress = (snap.total_bytes > 0)
        ? std::clamp(static_cast<float>(snap.transferred_bytes) / static_cast<float>(snap.total_bytes), 0.0f, 1.0f)
        : (snap.state == net::TransferState::Completed ? 1.0f : 0.0f);

    Color state_color = accent;
    std::string badge_text = "Active";
    if (snap.state == net::TransferState::WaitingAccept) {
        state_color = kWarning;
        badge_text = "Waiting";
    } else if (snap.state == net::TransferState::Completed) {
        state_color = accent;
        badge_text = "Complete";
    } else if (snap.state == net::TransferState::Declined) {
        state_color = kDanger;
        badge_text = "Declined";
    } else if (snap.state == net::TransferState::Cancelled) {
        state_color = kWarning;
        badge_text = "Cancelled";
    } else if (snap.state == net::TransferState::Failed) {
        state_color = kDanger;
        badge_text = "Failed";
    }

    // All bytes can arrive before the file has been saved or acknowledged.
    const bool complete = snap.state == net::TransferState::Completed;
    const int percent = complete ? 100 : std::min(99, static_cast<int>(progress * 100.0f));

    bool sending = (snap.direction != net::TransferDirection::Receiving);
    std::string left_name = sending ? store.user_name() : snap.peer.name;
    uint32_t left_color = sending ? store.avatar_color() : snap.peer.avatar_color;
    std::string right_name = sending ? snap.peer.name : store.user_name();
    uint32_t right_color = sending ? snap.peer.avatar_color : store.avatar_color();

    std::string first_saved_path;
    size_t saved = 0;
    std::vector<Widget> file_cards;
    for (const auto& f : snap.files) {
        bool is_done = (f.status == "Done");
        if (is_done && !f.local_path.empty()) {
            if (first_saved_path.empty()) first_saved_path = f.local_path;
            ++saved;
        }
        float fp = (f.size_bytes > 0)
            ? std::clamp(static_cast<float>(f.transferred_bytes) / static_cast<float>(f.size_bytes), 0.0f, 1.0f)
            : (is_done ? 1.0f : 0.0f);
        const bool declined = snap.state == net::TransferState::Declined;
        const bool cancelled = snap.state == net::TransferState::Cancelled;
        const std::string status = is_done ? (sending ? "Sent" : "Saved")
            : declined ? "Declined" : cancelled ? "Cancelled"
            : snap.state == net::TransferState::Failed ? "Failed" : f.status;
        const Color fc = is_done || is_active ? accent : state_color;
        const auto path = f.local_path;
        std::vector<Widget> details;
        details.push_back(Row({
            .gap = 8.0f,
            .cross_axis = CrossAxisAlignment::Center,
            .children = {
                icon(is_done ? Icons.check_circle : is_active ? Icons.file : Icons.alert_triangle, 19.0f, fc),
                FlexItem(Text(f.name, {.font_size = 15.0f, .weight = FontWeight::SemiBold,
                    .color = kText, .overflow = TextOverflow::Ellipsis, .max_lines = 1}))
            }
        }));
        if (!is_done && is_active) {
            details.push_back(ProgressView({.progress = fp, .accent = fc, .is_dark = true}));
        }
        const auto size = is_active && !is_done
            ? net::format_bytes(f.transferred_bytes) + " / " + net::format_bytes(f.size_bytes)
            : net::format_bytes(f.size_bytes);
        details.push_back(Row({
            .main_axis = MainAxisAlignment::SpaceBetween,
            .children = {
                Text(size, {.font_size = 13.0f, .color = kMuted}),
                Text(status, {.font_size = 13.0f, .weight = FontWeight::SemiBold, .color = fc})
            }
        }));
        if (is_done && !path.empty()) {
            details.push_back(Row({.gap = 10.0f, .children = {
                FlexItem(Button({
                    .label = "Open", .height = 44.0f, .corner_radius = 14.0f,
                    .color = accent.with_alpha(28), .text_color = accent,
                    .on_tap = [path]() {
                        if (!native::FileSystem::open_file(path).ok())
                            showToast("Could not open file", Icons.alert_triangle, kWarning);
                    }
                })),
                FlexItem(Button({
                    .label = "Folder", .height = 44.0f, .corner_radius = 14.0f,
                    .color = kSurfaceHi, .text_color = kText,
                    .on_tap = [path]() {
                        if (!native::FileSystem::reveal_in_explorer(path).ok())
                            showToast("Could not open folder", Icons.alert_triangle, kWarning);
                    }
                }))
            }}));
        }
        file_cards.push_back(Container({
            .padding = EdgeInsets::all(16.0f),
            .corner_radius = 18.0f,
            .border_width = 1.0f,
            .color = kSurface,
            .border_color = kBorder,
            .children = { Column({
                .gap = 12.0f,
                .cross_axis = CrossAxisAlignment::Stretch,
                .children = std::move(details)
            }) }
        }));
    }

    std::vector<Widget> actions;
    if (is_active) {
        actions.push_back(FlexItem(Button({
            .label = "Cancel Transfer",
            .height = 48.0f,
            .corner_radius = 24.0f,
            .color = kDanger.with_alpha(36),
            .text_color = kDanger,
            .on_tap = [&store]() {
                showDialog({
                    .title = "Cancel Transfer?",
                    .message = "Files already saved will stay on the device. Incomplete files will be removed.",
                    .cancel_label = "Keep Going",
                    .confirm_label = "Cancel Transfer",
                    .confirm_color = kDanger,
                    .on_confirm = [&store]() {
                        store.confirm_cancel_and_leave_transfer();
                    }
                });
            }
        })));
    } else {
        if (!sending && !first_saved_path.empty()) {
            actions.push_back(FlexItem(Button({
                .label = "Show folder",
                .height = 48.0f,
                .corner_radius = 24.0f,
                .color = kSurfaceHi,
                .text_color = kText,
                .on_tap = [first_saved_path]() {
                    auto st = native::FileSystem::reveal_in_explorer(first_saved_path);
                    if (!st.ok()) showToast("Could not open folder", Icons.alert_triangle, kWarning);
                }
            })));
        }
        actions.push_back(FlexItem(Button({
            .label = "Done",
            .height = 48.0f,
            .corner_radius = 24.0f,
            .color = accent,
            .text_color = on_acc,
            .on_tap = [&store]() {
                store.leave_transfer_view();
            }
        })));
    }

    std::string summary = std::to_string(percent) + "%";
    if (!sending && !snap.files.empty() && !is_active) {
        summary = std::to_string(saved) + " of " + std::to_string(snap.files.size()) + " saved";
    } else if (snap.state == net::TransferState::Active && snap.total_bytes > 0 &&
               snap.transferred_bytes >= snap.total_bytes) {
        summary = "Finishing";
    }

    const auto volume = net::format_bytes(snap.transferred_bytes) + " / " + net::format_bytes(snap.total_bytes);
    const auto caption = complete && !sending && !first_saved_path.empty() &&
                         compile_time_platform() != TargetPlatform::IOS
        ? "Saved in " + friendly_folder_name(std::filesystem::path(first_saved_path).parent_path().string())
        : snap.status_message;
    const float gutter = std::max(16.0f, (MediaQuery::of().width - 560.0f) * 0.5f);
    return SafeArea(
        Container({
            .color = kBg,
            .children = {
                Column({
                    .gap = 0.0f,
                    .cross_axis = CrossAxisAlignment::Stretch,
                    .children = {
                        Padding({
                            .padding = EdgeInsets::symmetric(gutter, 16.0f),
                            .children = {
                                Row({
                                    .main_axis = MainAxisAlignment::SpaceBetween,
                                    .cross_axis = CrossAxisAlignment::Center,
                                    .children = {
                                        Text(snap.direction == net::TransferDirection::GroupBroadcast
                                                 ? "Group Transfer"
                                                 : (sending ? "Sending Files" : "Receiving Files"),
                                             {.font_size = 22.0f, .weight = FontWeight::Bold, .color = kText}),
                                        build_pill(badge_text, state_color)
                                    }
                                })
                            }
                        }),
                        FlexItem(ScrollView({
                            .key = "transfer_files_scroll",
                            .padding = EdgeInsets::symmetric(gutter, 4.0f),
                            .children = {
                                Column({
                                    .gap = 16.0f,
                                    .cross_axis = CrossAxisAlignment::Stretch,
                                    .children = {
                                        Container({
                                            .padding = EdgeInsets::all(20.0f),
                                            .corner_radius = 20.0f,
                                            .border_width = 1.0f,
                                            .color = kSurface,
                                            .border_color = state_color.with_alpha(95),
                                            .children = {
                                                Column({
                                                    .gap = 10.0f,
                                                    .cross_axis = CrossAxisAlignment::Stretch,
                                                    .children = {
                                                        Row({
                                                            .gap = 12.0f,
                                                            .main_axis = MainAxisAlignment::SpaceBetween,
                                                            .cross_axis = CrossAxisAlignment::Center,
                                                            .children = {
                                                                FlexItem(Column({
                                                                    .gap = 6.0f,
                                                                    .cross_axis = CrossAxisAlignment::Stretch,
                                                                    .children = {
                                                                        Center(build_avatar(left_color, 46.0f)),
                                                                        Center(Text(left_name, {
                                                                            .font_size = 13.5f,
                                                                            .weight = FontWeight::Bold,
                                                                            .color = kText,
                                                                            .overflow = TextOverflow::Ellipsis,
                                                                            .max_lines = 1
                                                                        }))
                                                                    }
                                                                })),
                                                                Container({
                                                                    .width = 44.0f,
                                                                    .height = 44.0f,
                                                                    .corner_radius = 22.0f,
                                                                    .color = state_color.with_alpha(30),
                                                                    .children = {
                                                                        Center(Icon(Icons.arrow_right, {.size = 22.0f, .color = state_color}))
                                                                    }
                                                                }),
                                                                FlexItem(Column({
                                                                    .gap = 6.0f,
                                                                    .cross_axis = CrossAxisAlignment::Stretch,
                                                                    .children = {
                                                                        Center(build_avatar(right_color, 46.0f)),
                                                                        Center(Text(right_name, {
                                                                            .font_size = 13.5f,
                                                                            .weight = FontWeight::Bold,
                                                                            .color = kText,
                                                                            .overflow = TextOverflow::Ellipsis,
                                                                            .max_lines = 1
                                                                        }))
                                                                    }
                                                                }))
                                                            }
                                                        }),
                                                        Row({
                                                            .main_axis = MainAxisAlignment::SpaceBetween,
                                                            .children = {
                                                                Text(summary, {.font_size = 23.0f, .weight = FontWeight::Bold, .color = kText}),
                                                                Text(is_active && snap.speed_bps > 0 ? net::format_speed(snap.speed_bps) : "",
                                                                     {.font_size = 14.0f, .weight = FontWeight::Bold, .color = state_color})
                                                            }
                                                        }),
                                                        ProgressView({.progress = progress, .accent = state_color, .is_dark = true}),
                                                        Text(volume, {.font_size = 14.0f, .weight = FontWeight::SemiBold, .color = kText}),
                                                        Text(caption, {
                                                            .font_size = 13.5f,
                                                            .color = kMuted,
                                                            .overflow = TextOverflow::Ellipsis,
                                                            .max_lines = 2
                                                        })
                                                    }
                                                })
                                            }
                                        }),
                                        Column({
                                            .gap = 10.0f,
                                            .cross_axis = CrossAxisAlignment::Stretch,
                                            .children = std::move(file_cards)
                                        })
                                    }
                                })
                            }
                        })),
                        Padding({
                            .padding = EdgeInsets::symmetric(gutter, 16.0f),
                            .children = { Row({.gap = 12.0f, .children = std::move(actions)}) }
                        })
                    }
                })
            }
        })
    );
}

} // namespace infinity
