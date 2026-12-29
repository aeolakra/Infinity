#include "screens/receive_screen.hpp"
#include "screens/ui_theme.hpp"

#include <thread>

namespace infinity {

using namespace pixelzero;
using namespace infinity::ui;

Widget build_receive_screen(InfinityStore& store) {
    auto& eng = store.engine();
    bool receiving = eng.is_receiving();
    std::string ip = eng.local_ip();
    uint16_t port = eng.listen_port();
    std::string addr_str = ip + " : " + std::to_string(port);
    Color accent = accent_of(store.avatar_color());
    Color on_acc = on_accent_of(store.avatar_color());

    std::vector<Widget> content;
    content.push_back(build_page_header(
        "Receive",
        "Share over the same Wi-Fi network",
        build_status_pill(receiving ? "Online" : "Offline", receiving ? accent : kMuted, true)
    ));

    // Open, breathable hero radar avatar directly on canvas (zero heavy card box / border!)
    content.push_back(Padding({
        .padding = EdgeInsets::symmetric(0.0f, 18.0f),
        .children = {
            Column({
                .gap = 16.0f,
                .cross_axis = CrossAxisAlignment::Center,
                .children = {
                    build_radar_hero(
                        build_avatar(store.avatar_color(), 84.0f),
                        receiving ? accent : kMuted,
                        receiving,
                        184.0f
                    ),
                    Column({
                        .gap = 8.0f,
                        .cross_axis = CrossAxisAlignment::Center,
                        .children = {
                            Text(store.user_name(), {
                                .font_size = 24.0f,
                                .weight = FontWeight::Bold,
                                .color = kText
                            }),
                            // Tap-to-copy network address pill
                            GestureDetector(
                                GestureCallbacks{.on_tap = [ip, port, accent]() {
                                    (void)native::Clipboard::copy(ip + ":" + std::to_string(port));
                                    showToast("Address copied", Icons.copy, accent);
                                }},
                                Container({
                                    .padding = EdgeInsets::symmetric(14.0f, 13.0f),
                                    .corner_radius = 999.0f,
                                    .border_width = 1.0f,
                                    .color = kSurface,
                                    .border_color = kBorder,
                                    .children = {
                                        Row({
                                            .gap = 8.0f,
                                            .cross_axis = CrossAxisAlignment::Center,
                                            .children = {
                                                Text(addr_str, {
                                                    .font_size = 14.5f,
                                                    .weight = FontWeight::Medium,
                                                    .color = Color::from_rgb(0xD5D5DE)
                                                }),
                                                icon(Icons.copy, 13.5f, kMuted)
                                            }
                                        })
                                    }
                                })
                            )
                        }
                    }),
                    Padding({
                        .padding = EdgeInsets{.top = 6.0f},
                        .children = {
                            Button({
                                .label = receiving ? "Stop Receiving" : "Start Receiving",
                                .width = 248.0f,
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
                                            showToast("Now visible on network", Icons.check_circle, accent);
                                        } else {
                                            showToast("Failed to start server", Icons.alert_triangle, kDanger);
                                        }
                                    }
                                }
                            })
                        }
                    })
                }
            })
        }
    }));

    // Clean Save Destination card (on iOS, always saves to Files App -> On My iPhone / Infinity)
    const bool is_ios = (compile_time_platform() == TargetPlatform::IOS);
    std::string friendly_dir = is_ios ? "Files App · Infinity" : friendly_folder_name(store.save_dir());
    std::vector<Widget> save_row_children;
    save_row_children.push_back(Container({
        .width = 44.0f,
        .height = 44.0f,
        .corner_radius = 12.0f,
        .color = accent.with_alpha(24),
        .children = { Center(icon(Icons.folder, 21.0f, accent)) }
    }));
    save_row_children.push_back(FlexItem(Column({
        .gap = 3.0f,
        .cross_axis = CrossAxisAlignment::Stretch,
        .children = {
            Text("Save Location", {.font_size = 13.5f, .color = kMuted}),
            Text(friendly_dir, {
                .font_size = 16.5f,
                .weight = FontWeight::SemiBold,
                .color = kText,
                .overflow = TextOverflow::Ellipsis,
                .max_lines = 1
            })
        }
    })));
    if (is_ios) {
        save_row_children.push_back(Text("Open", {.font_size = 13.5f, .weight = FontWeight::SemiBold, .color = accent}));
        save_row_children.push_back(icon(Icons.chevron_right, 18.0f, kMuted));
    } else {
        save_row_children.push_back(Text("Change", {.font_size = 13.5f, .weight = FontWeight::SemiBold, .color = accent}));
        save_row_children.push_back(icon(Icons.chevron_right, 18.0f, kMuted));
    }
    Widget save_card = Container({
        .padding = EdgeInsets::all(18.0f),
        .corner_radius = 18.0f,
        .border_width = 1.0f,
        .color = kSurface,
        .border_color = kBorder,
        .children = {
            Row({
                .gap = 14.0f,
                .cross_axis = CrossAxisAlignment::Center,
                .children = std::move(save_row_children)
            })
        }
    });
    if (is_ios) {
        content.push_back(GestureDetector(
            GestureCallbacks{.on_tap = [&store]() {
                (void)native::FileSystem::reveal_in_explorer(store.save_dir());
            }},
            std::move(save_card)
        ));
    } else {
        content.push_back(GestureDetector(
            GestureCallbacks{.on_tap = [&store, accent]() {
                std::thread([&store, accent]() {
                    auto res = native::FilePicker::pick_directory();
                    if (res.has_value() && !res->empty()) {
                        store.set_save_dir(*res);
                        showToast("Save folder updated", Icons.folder, accent);
                    } else if (!res.has_value() && res.error().domain != ErrorDomain::Cancelled) {
                        showToast("Folder picker not available", Icons.info, kMuted);
                    }
                }).detach();
            }},
            std::move(save_card)
        ));
    }

    return ScrollView({
        .key = "receive_scroll",
        .padding = EdgeInsets::all(20.0f),
        .children = {
            Column({
                .gap = 16.0f,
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
    const auto first_name = offer.files.empty() ? std::string{} : offer.files.front().name;
    const auto extra = offer.files.size() > 1 ? "  + " + std::to_string(offer.files.size() - 1) + " more" : "";

    return Container({
        .key = "incoming_offer_backdrop",
        .color = Color{0, 0, 0, 178},
        .children = {
            Center(
                Container({
                    .width = modal_w,
                    .padding = EdgeInsets::all(22.0f),
                    .corner_radius = 28.0f,
                    .border_width = 1.0f,
                    .color = Color::from_rgb(0x1C1C1E),
                    .border_color = Color{255, 255, 255, 40},
                    .children = {
                        Column({
                            .gap = 14.0f,
                            .cross_axis = CrossAxisAlignment::Stretch,
                            .children = {
                                Row({
                                    .gap = 12.0f,
                                    .cross_axis = CrossAxisAlignment::Center,
                                    .children = {
                                        build_avatar(offer.sender.avatar_color, 48.0f),
                                        FlexItem(Column({
                                            .gap = 2.0f,
                                            .cross_axis = CrossAxisAlignment::Stretch,
                                            .children = {
                                                Text(offer.sender.name, {
                                                    .font_size = 18.0f,
                                                    .weight = FontWeight::Bold,
                                                    .color = kText,
                                                    .overflow = TextOverflow::Ellipsis,
                                                    .max_lines = 1
                                                }),
                                                Text(offer.sender.os + "  /  Incoming transfer", {
                                                    .font_size = 12.5f,
                                                    .color = kMuted
                                                })
                                            }
                                        }))
                                    }
                                }),
                                Container({
                                    .padding = EdgeInsets::all(14.0f),
                                    .corner_radius = 16.0f,
                                    .color = kBg,
                                    .children = { Column({
                                        .gap = 6.0f,
                                        .cross_axis = CrossAxisAlignment::Stretch,
                                        .children = {
                                            Text(summary, {.font_size = 16.0f, .weight = FontWeight::Bold, .color = kText}),
                                            Row({.children = {
                                                FlexItem(Text(first_name, {.font_size = 13.0f, .color = kMuted,
                                                    .overflow = TextOverflow::Ellipsis, .max_lines = 1})),
                                                Text(extra, {.font_size = 13.0f, .color = kMuted})
                                            }})
                                        }
                                    }) }
                                }),
                                Row({
                                    .gap = 12.0f,
                                    .children = {
                                        FlexItem(Button({
                                            .label = "Decline",
                                            .height = 48.0f,
                                            .corner_radius = 23.0f,
                                            .color = Color::from_rgb(0x2C2C2E),
                                            .text_color = kText,
                                            .on_tap = [&store]() { store.decline_pending_offer(); }
                                        })),
                                        FlexItem(Button({
                                            .label = "Accept",
                                            .height = 48.0f,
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
