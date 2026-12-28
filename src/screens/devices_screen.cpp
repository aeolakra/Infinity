#include "screens/devices_screen.hpp"
#include "screens/ui_theme.hpp"

#include <chrono>

namespace infinity {

using namespace pixelzero;
using namespace infinity::ui;

namespace {
std::chrono::steady_clock::time_point g_uuid_copied_at{};
bool g_uuid_copied = false;
} // namespace

Widget build_devices_screen(InfinityStore& store) {
    auto devices = store.known_devices();
    std::string my_uuid = store.device_uuid();
    Color accent = accent_of(store.avatar_color());

    bool show_copied = g_uuid_copied &&
        (std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::steady_clock::now() - g_uuid_copied_at).count() < 2200);

    Widget uuid_card = Container({
        .padding = EdgeInsets::all(16.0f),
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
                        .color = accent.with_alpha(24),
                        .children = { Center(icon(Icons.shield, 20.0f, accent)) }
                    }),
                    FlexItem(Column({
                        .gap = 2.0f,
                        .cross_axis = CrossAxisAlignment::Start,
                        .children = {
                            Text("Device UUID", {.font_size = 12.0f, .weight = FontWeight::SemiBold, .color = kMuted}),
                            Text(my_uuid, {
                                .font_size = 12.5f,
                                .weight = FontWeight::Medium,
                                .color = Color::from_rgb(0xD1D1DC),
                                .overflow = TextOverflow::Ellipsis,
                                .max_lines = 1
                            })
                        }
                    })),
                    GestureDetector(
                        GestureCallbacks{.on_tap = [my_uuid, accent]() {
                            (void)native::Clipboard::copy(my_uuid);
                            g_uuid_copied = true;
                            g_uuid_copied_at = std::chrono::steady_clock::now();
                            showToast("Device UUID copied", Icons.check, accent);
                            Navigator::request_rebuild();
                        }},
                        Container({
                            .padding = EdgeInsets::symmetric(12.0f, 8.0f),
                            .corner_radius = 999.0f,
                            .color = show_copied ? accent.with_alpha(28) : kSurfaceHi,
                            .children = {
                                Row({
                                    .gap = 6.0f,
                                    .cross_axis = CrossAxisAlignment::Center,
                                    .children = {
                                        icon(show_copied ? Icons.check : Icons.copy, 14.0f, show_copied ? accent : kText),
                                        Text(show_copied ? "Copied" : "Copy", {
                                            .font_size = 12.0f,
                                            .weight = FontWeight::SemiBold,
                                            .color = show_copied ? accent : kText
                                        })
                                    }
                                })
                            }
                        })
                    )
                }
            })
        }
    });

    if (devices.empty()) {
        return Padding({
            .padding = EdgeInsets::all(20.0f),
            .children = {
                Column({
                    .gap = 16.0f,
                    .cross_axis = CrossAxisAlignment::Stretch,
                    .children = {
                        build_page_header("Devices & Permissions", "Grant Always Allow to trusted devices for background transfers"),
                        std::move(uuid_card),
                        FlexItem(Center(Column({
                            .gap = 12.0f,
                            .cross_axis = CrossAxisAlignment::Center,
                            .children = {
                                Container({
                                    .width = 62.0f,
                                    .height = 62.0f,
                                    .corner_radius = 31.0f,
                                    .color = accent.with_alpha(18),
                                    .children = { Center(icon(Icons.shield, 26.0f, kMuted)) }
                                }),
                                Text("No devices paired yet", {.font_size = 16.0f, .weight = FontWeight::Bold, .color = kText}),
                                Text("Devices that connect or share with you will appear here.",
                                     {.font_size = 13.0f, .color = kMuted})
                            }
                        })))
                    }
                })
            }
        });
    }

    std::vector<Widget> body;
    body.push_back(build_page_header(
        "Devices & Permissions",
        "Grant Always Allow to trusted devices for background transfers"
    ));
    body.push_back(std::move(uuid_card));
    body.push_back(Text("Known Devices (" + std::to_string(devices.size()) + ")",
                        {.font_size = 13.5f, .weight = FontWeight::SemiBold, .color = kMuted}));

    for (const auto& d : devices) {
        std::string uid = d.uuid;
        bool allowed = d.always_allow;
        std::string short_id = uid.size() > 8 ? uid.substr(0, 8) : uid;

        body.push_back(Container({
            .padding = EdgeInsets::all(16.0f),
            .corner_radius = 16.0f,
            .border_width = 1.0f,
            .color = kSurface,
            .border_color = allowed ? accent.with_alpha(80) : kBorder,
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
                                Text(d.os + "  |  " + d.last_ip + "  |  " + short_id,
                                     {.font_size = 11.5f, .color = kMuted, .overflow = TextOverflow::Ellipsis, .max_lines = 1}),
                                Text(allowed ? "Always Allow (Auto-Accept)" : "Ask before receiving",
                                     {.font_size = 12.0f, .weight = FontWeight::SemiBold, .color = allowed ? accent : kMuted})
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
                                .children = { icon(Icons.trash, 15.0f, kMuted) }
                            })
                        )
                    }
                })
            }
        }));
    }

    return ScrollView({
        .key = "devices_scroll",
        .padding = EdgeInsets::all(20.0f),
        .children = {
            Column({
                .gap = 14.0f,
                .cross_axis = CrossAxisAlignment::Stretch,
                .children = std::move(body)
            })
        }
    });
}

} // namespace infinity
