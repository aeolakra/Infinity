#include "screens/transfer_screen.hpp"
#include "screens/ui_theme.hpp"

#include <algorithm>
#include <cstdio>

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
    std::string badge_text = "TRANSFERRING";
    if (snap.state == net::TransferState::WaitingAccept) {
        state_color = kWarning;
        badge_text = "WAITING";
    } else if (snap.state == net::TransferState::Completed) {
        state_color = accent;
        badge_text = "COMPLETED";
    } else if (snap.state == net::TransferState::Declined) {
        state_color = kDanger;
        badge_text = "DECLINED";
    } else if (snap.state == net::TransferState::Cancelled) {
        state_color = kWarning;
        badge_text = "CANCELLED";
    } else if (snap.state == net::TransferState::Failed) {
        state_color = kDanger;
        badge_text = "FAILED";
    }

    char pct_buf[32];
    std::snprintf(pct_buf, sizeof(pct_buf), "%.0f%%", progress * 100.0f);

    bool sending = (snap.direction != net::TransferDirection::Receiving);
    std::string left_name = sending ? store.user_name() : snap.peer.name;
    uint32_t left_color = sending ? store.avatar_color() : snap.peer.avatar_color;
    std::string right_name = sending ? snap.peer.name : store.user_name();
    uint32_t right_color = sending ? snap.peer.avatar_color : store.avatar_color();

    std::string first_saved_path = store.save_dir();
    std::vector<Widget> file_cards;
    for (const auto& f : snap.files) {
        bool is_done = (f.status == "Done");
        if (is_done && !f.local_path.empty() && first_saved_path == store.save_dir()) {
            first_saved_path = f.local_path;
        }
        float fp = (f.size_bytes > 0)
            ? std::clamp(static_cast<float>(f.transferred_bytes) / static_cast<float>(f.size_bytes), 0.0f, 1.0f)
            : (is_done ? 1.0f : 0.0f);
        Color fc = is_done ? accent
                 : (f.status == "Failed" || f.status == "Cancelled") ? kDanger
                 : accent;

        std::string fpath = f.local_path;
        std::vector<Widget> header_row;
        header_row.push_back(Icon(is_done ? Icons.check_circle : Icons.file, {.size = 18.0f, .color = fc}));
        header_row.push_back(FlexItem(Text(f.name, {
            .font_size = 14.0f,
            .weight = FontWeight::SemiBold,
            .color = kText,
            .overflow = TextOverflow::Ellipsis,
            .max_lines = 1
        })));
        if (is_done && !fpath.empty()) {
            header_row.push_back(GestureDetector(
                GestureCallbacks{.on_tap = [fpath]() {
                    auto st = native::FileSystem::open_file(fpath);
                    if (!st.ok()) showToast("Could not open file", Icons.alert_triangle, kWarning);
                }},
                Container({
                    .padding = EdgeInsets::symmetric(10.0f, 5.0f),
                    .corner_radius = 999.0f,
                    .color = accent.with_alpha(28),
                    .children = {
                        Row({
                            .gap = 5.0f,
                            .cross_axis = CrossAxisAlignment::Center,
                            .children = {
                                Icon(Icons.eye, {.size = 13.0f, .color = accent}),
                                Text("Open", {.font_size = 11.5f, .weight = FontWeight::Bold, .color = accent})
                            }
                        })
                    }
                })
            ));
            header_row.push_back(GestureDetector(
                GestureCallbacks{.on_tap = [fpath]() {
                    auto st = native::FileSystem::reveal_in_explorer(fpath);
                    if (!st.ok()) showToast("Could not open folder", Icons.alert_triangle, kWarning);
                }},
                Container({
                    .padding = EdgeInsets::all(6.0f),
                    .corner_radius = 999.0f,
                    .color = kSurfaceHi,
                    .children = { Icon(Icons.folder, {.size = 14.0f, .color = kText}) }
                })
            ));
        } else {
            header_row.push_back(Text(f.status, {.font_size = 12.0f, .weight = FontWeight::Bold, .color = fc}));
        }

        Widget card = Container({
            .padding = EdgeInsets::all(14.0f),
            .corner_radius = 16.0f,
            .border_width = 1.0f,
            .color = kSurface,
            .border_color = kBorder,
            .children = {
                Column({
                    .gap = 8.0f,
                    .cross_axis = CrossAxisAlignment::Stretch,
                    .children = {
                        Row({
                            .gap = 8.0f,
                            .cross_axis = CrossAxisAlignment::Center,
                            .children = std::move(header_row)
                        }),
                        ProgressView({.progress = fp, .accent = fc, .is_dark = true}),
                        Text(net::format_bytes(f.transferred_bytes) + " / " + net::format_bytes(f.size_bytes),
                             {.font_size = 12.0f, .color = kMuted})
                    }
                })
            }
        });

        if (is_done && !fpath.empty()) {
            card = GestureDetector(
                GestureCallbacks{.on_tap = [fpath]() {
                    (void)native::FileSystem::open_file(fpath);
                }},
                std::move(card)
            );
        }
        file_cards.push_back(std::move(card));
    }

    Widget action_bar = is_active
        ? Button({
              .label = "Cancel Transfer",
              .height = 48.0f,
              .corner_radius = 24.0f,
              .color = kDanger.with_alpha(36),
              .text_color = kDanger,
              .on_tap = [&store]() {
                  showDialog({
                      .title = "Cancel Transfer?",
                      .message = "Stopping now will disrupt the active transfer, close connections cleanly, and remove incomplete files.",
                      .cancel_label = "Keep Going",
                      .confirm_label = "Cancel Transfer",
                      .confirm_color = kDanger,
                      .on_confirm = [&store]() {
                          store.confirm_cancel_and_leave_transfer();
                      }
                  });
              }
          })
        : Row({
              .gap = 12.0f,
              .children = {
                  FlexItem(Button({
                      .label = "Show in Folder",
                      .height = 48.0f,
                      .corner_radius = 24.0f,
                      .color = kSurfaceHi,
                      .text_color = kText,
                      .on_tap = [first_saved_path]() {
                          auto st = native::FileSystem::reveal_in_explorer(first_saved_path);
                          if (!st.ok()) showToast("Could not open folder", Icons.alert_triangle, kWarning);
                      }
                  })),
                  FlexItem(Button({
                      .label = "Done",
                      .height = 48.0f,
                      .corner_radius = 24.0f,
                      .color = accent,
                      .text_color = on_acc,
                      .on_tap = [&store]() {
                          store.leave_transfer_view();
                      }
                  }))
              }
          });

    return SafeArea(
        Container({
            .color = kBg,
            .children = {
                Column({
                    .gap = 0.0f,
                    .cross_axis = CrossAxisAlignment::Stretch,
                    .children = {
                        Padding({
                            .padding = EdgeInsets::symmetric(20.0f, 16.0f),
                            .children = {
                                Row({
                                    .main_axis = MainAxisAlignment::SpaceBetween,
                                    .cross_axis = CrossAxisAlignment::Center,
                                    .children = {
                                        Text(snap.direction == net::TransferDirection::GroupBroadcast
                                                 ? "Group Transfer"
                                                 : (sending ? "Sending Files" : "Receiving Files"),
                                             {.font_size = 23.0f, .weight = FontWeight::Bold, .color = kText}),
                                        build_pill(badge_text, state_color)
                                    }
                                })
                            }
                        }),
                        FlexItem(ScrollView({
                            .key = "transfer_files_scroll",
                            .padding = EdgeInsets::symmetric(20.0f, 4.0f),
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
                                                    .gap = 16.0f,
                                                    .cross_axis = CrossAxisAlignment::Stretch,
                                                    .children = {
                                                        Row({
                                                            .gap = 12.0f,
                                                            .main_axis = MainAxisAlignment::SpaceBetween,
                                                            .cross_axis = CrossAxisAlignment::Center,
                                                            .children = {
                                                                FlexItem(Column({
                                                                    .gap = 6.0f,
                                                                    .cross_axis = CrossAxisAlignment::Center,
                                                                    .children = {
                                                                        build_avatar(left_color, 58.0f),
                                                                        Text(left_name, {
                                                                            .font_size = 13.5f,
                                                                            .weight = FontWeight::Bold,
                                                                            .color = kText,
                                                                            .overflow = TextOverflow::Ellipsis,
                                                                            .max_lines = 1
                                                                        })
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
                                                                    .cross_axis = CrossAxisAlignment::Center,
                                                                    .children = {
                                                                        build_avatar(right_color, 58.0f),
                                                                        Text(right_name, {
                                                                            .font_size = 13.5f,
                                                                            .weight = FontWeight::Bold,
                                                                            .color = kText,
                                                                            .overflow = TextOverflow::Ellipsis,
                                                                            .max_lines = 1
                                                                        })
                                                                    }
                                                                }))
                                                            }
                                                        }),
                                                        ProgressView({.progress = progress, .accent = state_color, .is_dark = true}),
                                                        Row({
                                                            .main_axis = MainAxisAlignment::SpaceBetween,
                                                            .children = {
                                                                Text(std::string(pct_buf) + "  |  " +
                                                                         net::format_bytes(snap.transferred_bytes) + " / " +
                                                                         net::format_bytes(snap.total_bytes),
                                                                     {.font_size = 13.0f, .weight = FontWeight::SemiBold, .color = kText}),
                                                                Text(is_active ? net::format_speed(snap.speed_bps) : "",
                                                                     {.font_size = 13.0f, .weight = FontWeight::Bold, .color = state_color})
                                                            }
                                                        }),
                                                        Text(snap.status_message, {
                                                            .font_size = 12.5f,
                                                            .color = kMuted,
                                                            .overflow = TextOverflow::Ellipsis,
                                                            .max_lines = 1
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
                            .padding = EdgeInsets::all(20.0f),
                            .children = { std::move(action_bar) }
                        })
                    }
                })
            }
        })
    );
}

} // namespace infinity
