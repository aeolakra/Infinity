#include "screens/send_screen.hpp"
#include "screens/ui_theme.hpp"

#include <thread>

namespace infinity {

using namespace pixelzero;
using namespace infinity::ui;

namespace {
// Runs native file picker on a worker thread so Android Activity & Win32 dialog never block UI thread
void pick_and_send_to_peer_async(InfinityStore& store, const net::PeerInfo& peer) {
    std::thread([&store, peer]() {
        auto res = native::FilePicker::pick_files({}, true);
        if (!res.has_value() || res->empty()) {
            if (!res.has_value() && res.error().domain != ErrorDomain::Cancelled) {
                showToast("File picker unavailable on this platform", Icons.alert_triangle, kWarning);
            }
            return;
        }
        store.engine().send_files_to_peer(peer, *res);
    }).detach();
}
} // namespace

Widget build_send_screen(InfinityStore& store) {
    auto peers = store.engine().discovered_peers();
    Color accent = accent_of(store.avatar_color());
    Color on_acc = on_accent_of(store.avatar_color());

    Widget header = build_page_header(
        "Send",
        "Tap a nearby device to pick and send files",
        GestureDetector(
            GestureCallbacks{.on_tap = [&store, accent]() {
                store.engine().stop_discovery();
                store.engine().start_discovery();
                showToast("Scanning network...", Icons.refresh_cw, accent);
            }},
            Container({
                .padding = EdgeInsets::symmetric(16.0f, 9.0f),
                .corner_radius = 999.0f,
                .color = accent,
                .children = {
                    Row({
                        .gap = 6.0f,
                        .cross_axis = CrossAxisAlignment::Center,
                        .children = {
                            icon(Icons.refresh_cw, 15.0f, on_acc),
                            Text("Scan", {.font_size = 14.5f, .weight = FontWeight::Bold, .color = on_acc})
                        }
                    })
                }
            })
        )
    );

    // Compact secondary Direct IP Connect bar at bottom
    Widget direct_ip_bar = Container({
        .padding = EdgeInsets::all(14.0f),
        .corner_radius = 18.0f,
        .border_width = 1.0f,
        .color = kSurface,
        .border_color = kBorder,
        .children = {
            Column({
                .gap = 8.0f,
                .cross_axis = CrossAxisAlignment::Stretch,
                .children = {
                    Text("Direct IP Connect", {.font_size = 14.5f, .weight = FontWeight::SemiBold, .color = kMuted}),
                    Row({
                        .gap = 10.0f,
                        .cross_axis = CrossAxisAlignment::Center,
                        .children = {
                            FlexItem(TextField({
                                .key = "direct_ip_input",
                                .text = store.manual_ip_draft,
                                .placeholder = "192.168.1.42",
                                .leading_icon = Icons.globe,
                                .on_changed = [&store](const std::string& v) { store.manual_ip_draft = v; }
                            })),
                            Button({
                                .label = "Pick Files",
                                .width = 114.0f,
                                .height = 46.0f,
                                .corner_radius = 23.0f,
                                .color = accent,
                                .text_color = on_acc,
                                .on_tap = [&store]() {
                                    if (store.manual_ip_draft.empty()) {
                                        showToast("Enter a target IP address", Icons.alert_triangle, kWarning);
                                        return;
                                    }
                                    std::string host = store.manual_ip_draft;
                                    uint16_t port = 53317;
                                    auto colon = host.rfind(':');
                                    if (colon != std::string::npos) {
                                        try { port = static_cast<uint16_t>(std::stoi(host.substr(colon + 1))); } catch (...) {}
                                        host = host.substr(0, colon);
                                    }
                                    net::PeerInfo manual{};
                                    manual.id = store.manual_ip_draft;
                                    manual.name = store.manual_ip_draft;
                                    manual.os = "Direct LAN";
                                    manual.host = host;
                                    manual.port = port;
                                    pick_and_send_to_peer_async(store, manual);
                                }
                            })
                        }
                    })
                }
            })
        }
    });

    if (peers.empty()) {
        // Open, breathable radar discovery area (zero heavy box!)
        return Padding({
            .padding = EdgeInsets::all(20.0f),
            .children = {
                Column({
                    .gap = 16.0f,
                    .cross_axis = CrossAxisAlignment::Stretch,
                    .children = {
                        std::move(header),
                        FlexItem(Center(Column({
                            .gap = 14.0f,
                            .cross_axis = CrossAxisAlignment::Center,
                            .children = {
                                build_radar_hero(icon(Icons.wifi, 32.0f, accent), accent, true, 156.0f),
                                Text("Looking for nearby devices...", {
                                    .font_size = 18.0f,
                                    .weight = FontWeight::Bold,
                                    .color = kText
                                }),
                                Text("Open Infinity on another device on the same Wi-Fi network.", {
                                    .font_size = 14.5f,
                                    .color = kMuted
                                })
                            }
                        }))),
                        std::move(direct_ip_bar)
                    }
                })
            }
        });
    }

    std::vector<Widget> peer_cards;
    for (const auto& peer : peers) {
        peer_cards.push_back(GestureDetector(
            GestureCallbacks{.on_tap = [&store, peer]() {
                pick_and_send_to_peer_async(store, peer);
            }},
            Container({
                .padding = EdgeInsets::all(16.0f),
                .corner_radius = 18.0f,
                .border_width = 1.0f,
                .color = kSurface,
                .border_color = kBorder,
                .children = {
                    Row({
                        .gap = 14.0f,
                        .cross_axis = CrossAxisAlignment::Center,
                        .children = {
                            build_avatar(peer.avatar_color, 50.0f),
                            FlexItem(Column({
                                .gap = 3.0f,
                                .cross_axis = CrossAxisAlignment::Start,
                                .children = {
                                    Text(peer.name, {.font_size = 17.0f, .weight = FontWeight::Bold, .color = kText}),
                                    Text(peer.os + "  |  " + peer.host + " : " + std::to_string(peer.port),
                                         {.font_size = 14.0f, .color = kMuted})
                                }
                            })),
                            Container({
                                .padding = EdgeInsets::symmetric(14.0f, 8.0f),
                                .corner_radius = 999.0f,
                                .color = accent.with_alpha(26),
                                .children = {
                                    Row({
                                        .gap = 6.0f,
                                        .cross_axis = CrossAxisAlignment::Center,
                                        .children = {
                                            icon(Icons.send, 14.0f, accent),
                                            Text("Send", {.font_size = 12.5f, .weight = FontWeight::Bold, .color = accent})
                                        }
                                    })
                                }
                            })
                        }
                    })
                }
            })
        ));
    }

    return Padding({
        .padding = EdgeInsets::all(20.0f),
        .children = {
            Column({
                .gap = 16.0f,
                .cross_axis = CrossAxisAlignment::Stretch,
                .children = {
                    std::move(header),
                    FlexItem(ScrollView({
                        .key = "send_peers_scroll",
                        .children = {
                            Column({
                                .gap = 12.0f,
                                .cross_axis = CrossAxisAlignment::Stretch,
                                .children = std::move(peer_cards)
                            })
                        }
                    })),
                    std::move(direct_ip_bar)
                }
            })
        }
    });
}

} // namespace infinity
