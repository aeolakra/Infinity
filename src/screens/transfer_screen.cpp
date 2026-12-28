#include "screens/transfer_screen.hpp"
#include "screens/ui_theme.hpp"

#include <algorithm>
#include <cstdio>

namespace infinity {

using namespace pixelzero;
using namespace infinity::ui;

Widget build_transfer_screen(InfinityStore& store) {
    auto snap = store.engine().session_snapshot();
    bool is_active = (snap.state == net::TransferState::Active ||
                      snap.state == net::TransferState::WaitingAccept);

    // Protect active transfers against accidental OS back gestures / keys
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

    Color state_color = kAccent;
    std::string badge_text = "TRANSFERRING";
    if (snap.state == net::TransferState::WaitingAccept) {
        state_color = kWarning;
        badge_text = "WAITING";
    } else if (snap.state == net::TransferState::Completed) {
        state_color = kSuccess;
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

    std::vector<Widget> file_cards;
    for (const auto& f : snap.files) {
        float fp = (f.size_bytes > 0)
            ? std::clamp(static_cast<float>(f.transferred_bytes) / static_cast<float>(f.size_bytes), 0.0f, 1.0f)
            : (f.status == "Done" ? 1.0f : 0.0f);
        Color fc = (f.status == "Done") ? kSuccess
                 : (f.status == "Failed" || f.status == "Cancelled") ? kDanger
                 : kAccent;

        file_cards.push_back(Container({
            .padding = EdgeInsets::all(14.0f),
            .corner_radius = 14.0f,
            .border_width = 1.0f,
            .color = kSurface,
            .border_color = kBorder,
            .children = {
                Column({
                    .gap = 8.0f,
                    .cross_axis = CrossAxisAlignment::Stretch,
                    .children = {
                        Row({
                            .gap = 10.0f,
                            .cross_axis = CrossAxisAlignment::Center,
                            .children = {
                                Icon(f.status == "Done" ? Icons.check_circle : Icons.file, {.size = 18.0f, .color = fc}),
                                FlexItem(Text(f.name, {
                                    .font_size = 13.5f,
                                    .weight = FontWeight::SemiBold,
                                    .color = kText,
                                    .overflow = TextOverflow::Ellipsis,
                                    .max_lines = 1
                                })),
                                Text(f.status, {.font_size = 12.0f, .weight = FontWeight::Bold, .color = fc})
                            }
                        }),
                        ProgressView({.progress = fp, .accent = fc, .is_dark = true}),
                        Text(net::format_bytes(f.transferred_bytes) + " / " + net::format_bytes(f.size_bytes),
                             {.font_size = 11.5f, .color = kMuted})
                    }
                })
            }
        }));
    }

    Widget action_btn = is_active
        ? Button({
              .label = "Cancel Transfer",
              .height = 48.0f,
              .corner_radius = 14.0f,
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
        : Button({
              .label = "Done",
              .height = 48.0f,
              .corner_radius = 14.0f,
              .color = kAccent,
              .text_color = kBg,
              .on_tap = []() {
                  Navigator::clear_back_intercept();
                  Navigator::pop();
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
                        // Top bar with NO back button (intentional transfer protection)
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
                                             {.font_size = 22.0f, .weight = FontWeight::Bold, .color = kText}),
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
                                        // Peer Profile Cards Bridge
                                        Container({
                                            .padding = EdgeInsets::all(20.0f),
                                            .corner_radius = 20.0f,
                                            .border_width = 1.0f,
                                            .color = kSurface,
                                            .border_color = state_color.with_alpha(90),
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
                                                                     {.font_size = 12.5f, .weight = FontWeight::SemiBold, .color = kText}),
                                                                Text(is_active ? net::format_speed(snap.speed_bps) : "",
                                                                     {.font_size = 12.5f, .weight = FontWeight::Bold, .color = state_color})
                                                            }
                                                        }),
                                                        Text(snap.status_message, {
                                                            .font_size = 12.5f,
                                                            .color = kMuted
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
                            .children = { std::move(action_btn) }
                        })
                    }
                })
            }
        })
    );
}

} // namespace infinity
