#include "screens/receive_screen.hpp"
#include "screens/ui_theme.hpp"

namespace infinity {

using namespace pixelzero;
using namespace infinity::ui;

Widget build_receive_screen(InfinityStore& store) {
    auto& eng = store.engine();
    bool receiving = eng.is_receiving();
    std::string ip = eng.local_ip();
    uint16_t port = eng.listen_port();
    Color accent = accent_of(store.avatar_color());
    Color on_acc = on_accent_of(store.avatar_color());

    std::vector<Widget> content;
    content.push_back(build_page_header(
        "Receive",
        "Make this device discoverable over Wi-Fi / LAN",
        build_pill(receiving ? "VISIBLE" : "OFFLINE", receiving ? accent : kMuted)
    ));

    // Hero Discoverable Card
    content.push_back(Container({
        .padding = EdgeInsets::all(24.0f),
        .corner_radius = 22.0f,
        .border_width = 1.0f,
        .color = kSurface,
        .border_color = receiving ? accent.with_alpha(110) : kBorder,
        .children = {
            Column({
                .gap = 16.0f,
                .cross_axis = CrossAxisAlignment::Center,
                .children = {
                    build_avatar(store.avatar_color(), 88.0f),
                    Column({
                        .gap = 4.0f,
                        .cross_axis = CrossAxisAlignment::Center,
                        .children = {
                            Text(store.user_name(), {
                                .font_size = 22.0f,
                                .weight = FontWeight::Bold,
                                .color = kText
                            }),
                            Text(store.device_os() + "  |  " + ip + ":" + std::to_string(port), {
                                .font_size = 13.5f,
                                .color = kMuted
                            })
                        }
                    }),
                    Container({
                        .padding = EdgeInsets::symmetric(14.0f, 8.0f),
                        .corner_radius = 999.0f,
                        .color = receiving ? accent.with_alpha(24) : kSurfaceHi,
                        .children = {
                            Row({
                                .gap = 8.0f,
                                .main_axis = MainAxisAlignment::Center,
                                .cross_axis = CrossAxisAlignment::Center,
                                .children = {
                                    Icon(receiving ? Icons.wifi : Icons.shield, {
                                        .size = 16.0f,
                                        .color = receiving ? accent : kMuted
                                    }),
                                    Text(receiving
                                             ? "mDNS active - ready to receive files"
                                             : "Receiving paused - tap below to go online",
                                         {.font_size = 13.0f, .color = receiving ? accent : kMuted})
                                }
                            })
                        }
                    }),
                    Button({
                        .label = receiving ? "Stop Receiving" : "Start Receiving",
                        .width = 250.0f,
                        .height = 48.0f,
                        .corner_radius = 24.0f,
                        .color = receiving ? kSurfaceHi : accent,
                        .text_color = receiving ? kText : on_acc,
                        .on_tap = [&store, receiving, accent]() {
                            if (receiving) {
                                store.engine().stop_receiving();
                                showToast("Stopped receiving", Icons.wifi, kMuted);
                            } else {
                                if (store.engine().start_receiving()) {
                                    showToast("Discoverable on LAN", Icons.check_circle, accent);
                                } else {
                                    showToast("Failed to start server", Icons.alert_triangle, kDanger);
                                }
                            }
                        }
                    })
                }
            })
        }
    }));

    // Save destination info (clickable to reveal folder in File Explorer!)
    content.push_back(GestureDetector(
        GestureCallbacks{.on_tap = [&store]() {
            (void)native::FileSystem::reveal_in_explorer(store.save_dir());
        }},
        Container({
            .padding = EdgeInsets::all(18.0f),
            .corner_radius = 18.0f,
            .border_width = 1.0f,
            .color = kSurface,
            .border_color = kBorder,
            .children = {
                Row({
                    .gap = 14.0f,
                    .cross_axis = CrossAxisAlignment::Center,
                    .children = {
                        Container({
                            .width = 42.0f,
                            .height = 42.0f,
                            .corner_radius = 12.0f,
                            .color = accent.with_alpha(28),
                            .children = { Center(Icon(Icons.folder, {.size = 20.0f, .color = accent})) }
                        }),
                        FlexItem(Column({
                            .gap = 2.0f,
                            .cross_axis = CrossAxisAlignment::Start,
                            .children = {
                                Text("Saving incoming files to", {.font_size = 12.5f, .color = kMuted}),
                                Text(store.save_dir(), {
                                    .font_size = 13.5f,
                                    .weight = FontWeight::Medium,
                                    .color = kText,
                                    .overflow = TextOverflow::Ellipsis,
                                    .max_lines = 1
                                })
                            }
                        })),
                        Icon(Icons.chevron_right, {.size = 18.0f, .color = kMuted})
                    }
                })
            }
        })
    ));

    // Group Sharing shortcut
    content.push_back(GestureDetector(
        GestureCallbacks{.on_tap = [&store]() {
            store.set_active_tab(NavTab::Group);
        }},
        Container({
            .padding = EdgeInsets::all(18.0f),
            .corner_radius = 18.0f,
            .border_width = 1.0f,
            .color = kSurface,
            .border_color = kBorder,
            .children = {
                Row({
                    .gap = 14.0f,
                    .cross_axis = CrossAxisAlignment::Center,
                    .children = {
                        Container({
                            .width = 42.0f,
                            .height = 42.0f,
                            .corner_radius = 12.0f,
                            .color = accent.with_alpha(28),
                            .children = { Center(Icon(Icons.users, {.size = 20.0f, .color = accent})) }
                        }),
                        FlexItem(Column({
                            .gap = 2.0f,
                            .cross_axis = CrossAxisAlignment::Start,
                            .children = {
                                Text("Group Sharing Mode", {.font_size = 15.0f, .weight = FontWeight::Bold, .color = kText}),
                                Text("Create or join a multi-device room to share with everyone at once", {.font_size = 12.5f, .color = kMuted})
                            }
                        })),
                        Icon(Icons.chevron_right, {.size = 18.0f, .color = kMuted})
                    }
                })
            }
        })
    ));

    return ScrollView({
        .key = "receive_scroll",
        .padding = EdgeInsets::all(20.0f),
        .children = {
            Column({
                .gap = 18.0f,
                .cross_axis = CrossAxisAlignment::Stretch,
                .children = std::move(content)
            })
        }
    });
}

// Sleek iOS-style Minimal Alert Dialog for Incoming Transfer Accept / Decline
Widget build_incoming_offer_overlay(InfinityStore& store) {
    if (!store.has_pending_offer()) return Widget{};
    auto offer = store.pending_offer();
    Color accent = accent_of(store.avatar_color());
    Color on_acc = on_accent_of(store.avatar_color());
    const auto mq = MediaQuery::of();
    float modal_w = std::min(360.0f, std::max(290.0f, mq.width - 48.0f));

    std::string summary = std::to_string(offer.files.size()) +
                          (offer.files.size() == 1 ? " file" : " files") +
                          " (" + net::format_bytes(offer.total_bytes) + ")";
    if (!offer.files.empty()) {
        summary += " - " + offer.files[0].name;
        if (offer.files.size() > 1) {
            summary += " +" + std::to_string(offer.files.size() - 1) + " more";
        }
    }

    return Container({
        .key = "incoming_offer_backdrop",
        .color = Color{0, 0, 0, 175},
        .children = {
            Center(
                Container({
                    .width = modal_w,
                    .padding = EdgeInsets::all(22.0f),
                    .corner_radius = 28.0f,
                    .border_width = 1.0f,
                    .color = Color::from_rgb(0x1C1C1E),
                    .border_color = Color{255, 255, 255, 42},
                    .children = {
                        Column({
                            .gap = 14.0f,
                            .cross_axis = CrossAxisAlignment::Stretch,
                            .children = {
                                Row({
                                    .gap = 12.0f,
                                    .cross_axis = CrossAxisAlignment::Center,
                                    .children = {
                                        build_avatar(offer.sender.avatar_color, 44.0f),
                                        FlexItem(Column({
                                            .gap = 2.0f,
                                            .cross_axis = CrossAxisAlignment::Start,
                                            .children = {
                                                Text(offer.sender.name, {
                                                    .font_size = 18.0f,
                                                    .weight = FontWeight::Bold,
                                                    .color = kText,
                                                    .overflow = TextOverflow::Ellipsis,
                                                    .max_lines = 1
                                                }),
                                                Text("Wants to send you files (" + offer.sender.os + ")", {
                                                    .font_size = 12.5f,
                                                    .color = kMuted
                                                })
                                            }
                                        }))
                                    }
                                }),
                                Text(summary, {
                                    .font_size = 14.0f,
                                    .color = Color::from_rgb(0xD1D1D6),
                                    .overflow = TextOverflow::Ellipsis,
                                    .max_lines = 2
                                }),
                                Row({
                                    .gap = 12.0f,
                                    .children = {
                                        FlexItem(Button({
                                            .label = "Decline",
                                            .height = 46.0f,
                                            .corner_radius = 23.0f,
                                            .color = Color::from_rgb(0x2C2C2E),
                                            .text_color = kText,
                                            .on_tap = [&store]() { store.decline_pending_offer(); }
                                        })),
                                        FlexItem(Button({
                                            .label = "Accept",
                                            .height = 46.0f,
                                            .corner_radius = 23.0f,
                                            .color = accent,
                                            .text_color = on_acc,
                                            .on_tap = [&store]() { store.accept_pending_offer(); }
                                        }))
                                    }
                                })
                            }
                        })
                    }
                })
            )
        }
    });
}

} // namespace infinity
