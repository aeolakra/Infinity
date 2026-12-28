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
    Color accent = Color::from_rgb(store.avatar_color());

    std::vector<Widget> content;
    content.push_back(build_page_header(
        "Receive",
        "Make this device discoverable over Wi-Fi / LAN",
        build_pill(receiving ? "VISIBLE" : "OFFLINE", receiving ? kSuccess : kMuted)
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
                                .font_size = 13.0f,
                                .color = kMuted
                            })
                        }
                    }),
                    Container({
                        .padding = EdgeInsets::symmetric(14.0f, 8.0f),
                        .corner_radius = 12.0f,
                        .color = receiving ? kSuccess.with_alpha(22) : kSurfaceHi,
                        .children = {
                            Row({
                                .gap = 8.0f,
                                .main_axis = MainAxisAlignment::Center,
                                .cross_axis = CrossAxisAlignment::Center,
                                .children = {
                                    Icon(receiving ? Icons.wifi : Icons.shield, {
                                        .size = 16.0f,
                                        .color = receiving ? kSuccess : kMuted
                                    }),
                                    Text(receiving
                                             ? "mDNS active - ready to receive files"
                                             : "Receiving paused - tap below to go online",
                                         {.font_size = 12.5f, .color = receiving ? kSuccess : kMuted})
                                }
                            })
                        }
                    }),
                    Button({
                        .label = receiving ? "Stop Receiving" : "Start Receiving",
                        .height = 48.0f,
                        .corner_radius = 14.0f,
                        .color = receiving ? kSurfaceHi : accent,
                        .text_color = receiving ? kText : kBg,
                        .on_tap = [&store, receiving]() {
                            if (receiving) {
                                store.engine().stop_receiving();
                                showToast("Stopped receiving", Icons.wifi, kMuted);
                            } else {
                                if (store.engine().start_receiving()) {
                                    showToast("Discoverable on LAN", Icons.check_circle, kSuccess);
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

    // Save destination info
    content.push_back(Container({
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
                            Text("Saving incoming files to", {.font_size = 12.0f, .color = kMuted}),
                            Text(store.save_dir(), {
                                .font_size = 13.5f,
                                .weight = FontWeight::Medium,
                                .color = kText,
                                .overflow = TextOverflow::Ellipsis,
                                .max_lines = 1
                            })
                        }
                    }))
                }
            })
        }
    }));

    // Group Sharing shortcut
    content.push_back(GestureDetector(
        GestureCallbacks{.on_tap = [&store]() {
            store.set_devices_subtab(1);
            store.set_active_tab(NavTab::Devices);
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
                            .color = Color::from_rgb(0x6366F1).with_alpha(32),
                            .children = { Center(Icon(Icons.users, {.size = 20.0f, .color = Color::from_rgb(0x818CF8)})) }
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

Widget build_incoming_offer_overlay(InfinityStore& store) {
    if (!store.has_pending_offer()) return Widget{};
    auto offer = store.pending_offer();
    const auto mq = MediaQuery::of();
    float modal_w = std::min(440.0f, std::max(300.0f, mq.width - 36.0f));

    std::vector<Widget> file_rows;
    size_t shown = std::min<size_t>(offer.files.size(), 5);
    for (size_t i = 0; i < shown; ++i) {
        const auto& f = offer.files[i];
        file_rows.push_back(Row({
            .gap = 10.0f,
            .cross_axis = CrossAxisAlignment::Center,
            .children = {
                Icon(Icons.file, {.size = 16.0f, .color = kAccent}),
                FlexItem(Text(f.name, {
                    .font_size = 13.0f,
                    .color = kText,
                    .overflow = TextOverflow::Ellipsis,
                    .max_lines = 1
                })),
                Text(net::format_bytes(f.size_bytes), {.font_size = 12.0f, .color = kMuted})
            }
        }));
    }
    if (offer.files.size() > shown) {
        file_rows.push_back(Text(
            "+ " + std::to_string(offer.files.size() - shown) + " more file(s)",
            {.font_size = 12.0f, .color = kMuted}
        ));
    }

    return Container({
        .key = "incoming_offer_backdrop",
        .color = Color{0, 0, 0, 185},
        .children = {
            Center(
                Container({
                    .width = modal_w,
                    .padding = EdgeInsets::all(24.0f),
                    .corner_radius = 22.0f,
                    .border_width = 1.0f,
                    .color = kSurface,
                    .border_color = kAccent.with_alpha(120),
                    .children = {
                        Column({
                            .gap = 16.0f,
                            .cross_axis = CrossAxisAlignment::Stretch,
                            .children = {
                                Row({
                                    .gap = 12.0f,
                                    .cross_axis = CrossAxisAlignment::Center,
                                    .children = {
                                        build_avatar(offer.sender.avatar_color, 52.0f),
                                        FlexItem(Column({
                                            .gap = 2.0f,
                                            .cross_axis = CrossAxisAlignment::Start,
                                            .children = {
                                                Text("Incoming Transfer", {.font_size = 12.0f, .weight = FontWeight::Bold, .color = kAccent}),
                                                Text(offer.sender.name, {.font_size = 18.0f, .weight = FontWeight::Bold, .color = kText}),
                                                Text(offer.sender.os + "  |  " + std::to_string(offer.files.size()) +
                                                         " file(s)  |  " + net::format_bytes(offer.total_bytes),
                                                     {.font_size = 12.5f, .color = kMuted})
                                            }
                                        }))
                                    }
                                }),
                                Container({
                                    .padding = EdgeInsets::all(12.0f),
                                    .corner_radius = 12.0f,
                                    .color = kSurfaceHi,
                                    .children = {
                                        Column({
                                            .gap = 8.0f,
                                            .cross_axis = CrossAxisAlignment::Stretch,
                                            .children = std::move(file_rows)
                                        })
                                    }
                                }),
                                Row({
                                    .gap = 12.0f,
                                    .children = {
                                        FlexItem(Button({
                                            .label = "Decline",
                                            .height = 46.0f,
                                            .corner_radius = 12.0f,
                                            .color = kDanger.with_alpha(38),
                                            .text_color = kDanger,
                                            .on_tap = [&store]() { store.decline_pending_offer(); }
                                        })),
                                        FlexItem(Button({
                                            .label = "Accept",
                                            .height = 46.0f,
                                            .corner_radius = 12.0f,
                                            .color = kSuccess,
                                            .text_color = kBg,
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
