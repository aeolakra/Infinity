#include "screens/devices_screen.hpp"
#include "screens/ui_theme.hpp"

namespace infinity {

using namespace pixelzero;
using namespace infinity::ui;

Widget build_devices_screen(InfinityStore& store) {
    auto devices = store.known_devices();
    std::string my_uuid = store.device_uuid();
    Color accent = accent_of(store.avatar_color());

    std::vector<Widget> body;
    body.push_back(build_page_header(
        "Devices & Permissions",
        "Manage trusted devices by UUID for automatic background transfers"
    ));

    body.push_back(Container({
        .padding = EdgeInsets::all(18.0f),
        .corner_radius = 18.0f,
        .border_width = 1.0f,
        .color = kSurface,
        .border_color = kBorder,
        .children = {
            Row({
                .gap = 12.0f,
                .cross_axis = CrossAxisAlignment::Center,
                .children = {
                    Container({
                        .width = 42.0f,
                        .height = 42.0f,
                        .corner_radius = 12.0f,
                        .color = accent.with_alpha(26),
                        .children = { Center(Icon(Icons.shield, {.size = 20.0f, .color = accent})) }
                    }),
                    FlexItem(Column({
                        .gap = 2.0f,
                        .cross_axis = CrossAxisAlignment::Start,
                        .children = {
                            Text("This Device UUID (Secure Storage)", {.font_size = 12.0f, .weight = FontWeight::Bold, .color = kMuted}),
                            Text(my_uuid, {
                                .font_size = 13.0f,
                                .weight = FontWeight::Medium,
                                .color = kText,
                                .overflow = TextOverflow::Ellipsis,
                                .max_lines = 1
                            })
                        }
                    })),
                    GestureDetector(
                        GestureCallbacks{.on_tap = [my_uuid, accent]() {
                            (void)native::Clipboard::copy(my_uuid);
                            showToast("Device UUID copied", Icons.copy, accent);
                        }},
                        Container({
                            .padding = EdgeInsets::all(10.0f),
                            .corner_radius = 999.0f,
                            .color = kSurfaceHi,
                            .children = { Icon(Icons.copy, {.size = 16.0f, .color = kText}) }
                        })
                    )
                }
            })
        }
    }));

    body.push_back(Text("Known Devices (" + std::to_string(devices.size()) + ")",
                        {.font_size = 13.5f, .weight = FontWeight::Bold, .color = kMuted}));

    if (devices.empty()) {
        body.push_back(Container({
            .padding = EdgeInsets::all(28.0f),
            .corner_radius = 18.0f,
            .border_width = 1.0f,
            .color = kSurface,
            .border_color = kBorder,
            .children = {
                Column({
                    .gap = 8.0f,
                    .cross_axis = CrossAxisAlignment::Center,
                    .children = {
                        Icon(Icons.shield, {.size = 32.0f, .color = kMuted}),
                        Text("No devices paired yet", {.font_size = 15.0f, .weight = FontWeight::Bold, .color = kText}),
                        Text("Devices discovered on your LAN or that send you files appear here so you can grant Always Allow permission.",
                             {.font_size = 12.5f, .color = kMuted})
                    }
                })
            }
        }));
    } else {
        for (const auto& d : devices) {
            std::string uid = d.uuid;
            bool allowed = d.always_allow;
            std::string short_id = uid.size() > 8 ? uid.substr(0, 8) : uid;

            body.push_back(Container({
                .padding = EdgeInsets::all(16.0f),
                .corner_radius = 16.0f,
                .border_width = 1.0f,
                .color = kSurface,
                .border_color = allowed ? accent.with_alpha(95) : kBorder,
                .children = {
                    Row({
                        .gap = 12.0f,
                        .cross_axis = CrossAxisAlignment::Center,
                        .children = {
                            build_avatar(d.avatar_color, 46.0f),
                            FlexItem(Column({
                                .gap = 3.0f,
                                .cross_axis = CrossAxisAlignment::Start,
                                .children = {
                                    Text(d.name, {.font_size = 15.0f, .weight = FontWeight::Bold, .color = kText}),
                                    Text(d.os + "  |  " + d.last_ip + "  |  ID " + short_id,
                                         {.font_size = 11.5f, .color = kMuted, .overflow = TextOverflow::Ellipsis, .max_lines = 1}),
                                    Text(allowed ? "Always Allow (Auto-Accept enabled)" : "Ask before receiving",
                                         {.font_size = 11.5f, .weight = FontWeight::SemiBold, .color = allowed ? accent : kMuted})
                                }
                            })),
                            Switch({
                                .key = "trust_" + uid,
                                .value = allowed,
                                .on_tap = [&store, uid, allowed, name = d.name, accent]() {
                                    store.set_device_always_allow(uid, !allowed);
                                    showToast(!allowed ? ("Always Allow enabled for " + name)
                                                       : ("Switched " + name + " to Ask Every Time"),
                                              Icons.shield, !allowed ? accent : kMuted);
                                }
                            }),
                            GestureDetector(
                                GestureCallbacks{.on_tap = [&store, uid]() {
                                    store.remove_known_device(uid);
                                    showToast("Device removed", Icons.trash, kMuted);
                                }},
                                Container({
                                    .padding = EdgeInsets::all(8.0f),
                                    .corner_radius = 999.0f,
                                    .color = kSurfaceHi,
                                    .children = { Icon(Icons.trash, {.size = 15.0f, .color = kMuted}) }
                                })
                            )
                        }
                    })
                }
            }));
        }
    }

    return ScrollView({
        .key = "devices_scroll",
        .padding = EdgeInsets::all(20.0f),
        .children = {
            Column({
                .gap = 16.0f,
                .cross_axis = CrossAxisAlignment::Stretch,
                .children = std::move(body)
            })
        }
    });
}

} // namespace infinity
