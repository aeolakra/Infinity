#include "screens/settings_screen.hpp"
#include "screens/ui_theme.hpp"

#include <thread>

namespace infinity {

using namespace pixelzero;
using namespace infinity::ui;

namespace {
std::string g_settings_name;
uint32_t g_settings_color = 0x1ED760;
bool g_settings_loaded = false;
} // namespace

Widget build_settings_screen(InfinityStore& store) {
    if (!g_settings_loaded) {
        g_settings_loaded = true;
        g_settings_name = store.user_name();
        g_settings_color = store.avatar_color();
    }

    Color accent = accent_of(store.avatar_color());
    Color on_acc = on_accent_of(store.avatar_color());

    // Refined swatch picker with smooth outer selection rings
    std::vector<Widget> swatches;
    for (uint32_t rgb : kAvatarColors) {
        bool sel = (rgb == g_settings_color);
        Color c = Color::from_rgb(rgb);
        Widget dot = Container({
            .width = 28.0f,
            .height = 28.0f,
            .corner_radius = 14.0f,
            .color = c,
            .children = sel ? std::vector<Widget>{Center(icon(Icons.check, 14.0f, on_accent_of(rgb)))}
                            : std::vector<Widget>{}
        });
        swatches.push_back(GestureDetector(
            GestureCallbacks{.on_tap = [&store, rgb]() {
                g_settings_color = rgb;
                store.save_profile(g_settings_name.empty() ? store.user_name() : g_settings_name, rgb);
                showToast("Accent color updated", Icons.palette, Color::from_rgb(rgb));
            }},
            Container({
                .width = 36.0f,
                .height = 36.0f,
                .corner_radius = 18.0f,
                .border_width = sel ? 2.0f : 0.0f,
                .color = Color{0, 0, 0, 0},
                .border_color = sel ? c.with_alpha(200) : Color{0, 0, 0, 0},
                .children = { Center(std::move(dot)) }
            })
        ));
    }

    std::vector<Widget> stream_pills;
    int cur_streams = store.parallel_streams();
    for (int n = 1; n <= 4; ++n) {
        bool active = (n == cur_streams);
        stream_pills.push_back(FlexItem(GestureDetector(
            GestureCallbacks{.on_tap = [&store, n, accent]() {
                store.set_parallel_streams(n);
                showToast("Parallel streams set to " + std::to_string(n), Icons.sliders, accent);
            }},
            Container({
                .height = 40.0f,
                .corner_radius = 20.0f,
                .border_width = 1.0f,
                .color = active ? accent : kSurfaceHi,
                .border_color = active ? accent : kBorder,
                .children = {
                    Center(Text(std::to_string(n) + (n == 1 ? " Stream" : " Streams"), {
                        .font_size = 12.5f,
                        .weight = FontWeight::Bold,
                        .color = active ? on_acc : kText
                    }))
                }
            })
        )));
    }

    std::string friendly_dir = friendly_folder_name(store.save_dir());

    return ScrollView({
        .key = "settings_scroll",
        .padding = EdgeInsets::all(20.0f),
        .children = {
            Column({
                .gap = 18.0f,
                .cross_axis = CrossAxisAlignment::Stretch,
                .children = {
                    build_page_header("Settings", "Profile, save folder, and transfer performance"),
                    Container({
                        .padding = EdgeInsets::all(24.0f),
                        .corner_radius = 20.0f,
                        .border_width = 1.0f,
                        .color = kSurface,
                        .border_color = kBorder,
                        .children = {
                            Column({
                                .gap = 16.0f,
                                .cross_axis = CrossAxisAlignment::Center,
                                .children = {
                                    Text("Discoverable Profile", {.font_size = 17.5f, .weight = FontWeight::Bold, .color = kText}),
                                    build_avatar(g_settings_color, 76.0f),
                                    Row({
                                        .gap = 10.0f,
                                        .main_axis = MainAxisAlignment::Center,
                                        .cross_axis = CrossAxisAlignment::Center,
                                        .children = std::move(swatches)
                                    }),
                                    Column({
                                        .gap = 8.0f,
                                        .cross_axis = CrossAxisAlignment::Stretch,
                                        .children = {
                                            Text("Discoverable Name", {.font_size = 14.0f, .weight = FontWeight::SemiBold, .color = kMuted}),
                                            TextField({
                                                .key = "settings_name_input",
                                                .text = g_settings_name,
                                                .placeholder = "Your device name",
                                                .leading_icon = Icons.user,
                                                .on_changed = [](const std::string& v) { g_settings_name = v; }
                                            })
                                        }
                                    }),
                                    Button({
                                        .label = "Save Profile",
                                        .width = 240.0f,
                                        .height = 46.0f,
                                        .corner_radius = 23.0f,
                                        .color = accent,
                                        .text_color = on_acc,
                                        .on_tap = [&store, accent]() {
                                            store.save_profile(g_settings_name, g_settings_color);
                                            showToast("Profile updated", Icons.check_circle, accent);
                                        }
                                    })
                                }
                            })
                        }
                    }),
                    Container({
                        .padding = EdgeInsets::all(20.0f),
                        .corner_radius = 18.0f,
                        .border_width = 1.0f,
                        .color = kSurface,
                        .border_color = kBorder,
                        .children = {
                            [&]() {
                                const bool is_ios = (compile_time_platform() == TargetPlatform::IOS);
                                std::vector<Widget> loc_children;
                                loc_children.push_back(Text("Default Save Location", {.font_size = 17.0f, .weight = FontWeight::Bold, .color = kText}));
                                loc_children.push_back(Column({
                                    .gap = 3.0f,
                                    .cross_axis = CrossAxisAlignment::Stretch,
                                    .children = {
                                        Text(is_ios ? "Files App · Infinity" : friendly_dir,
                                             {.font_size = 17.5f, .weight = FontWeight::SemiBold, .color = accent,
                                              .overflow = TextOverflow::Ellipsis, .max_lines = 1}),
                                        Text(is_ios ? "On My iPhone > Infinity (Documents)" : store.save_dir(), {
                                            .font_size = 13.0f,
                                            .color = kMuted,
                                            .overflow = TextOverflow::Ellipsis,
                                            .max_lines = 1
                                        })
                                    }
                                }));
                                loc_children.push_back(Text(
                                    is_ios
                                        ? "Received files are saved directly to your iPhone Documents folder and appear in the Files app."
                                        : "Files write safely and appear in this folder once complete.",
                                    {.font_size = 13.5f, .color = kMuted}));
                                if (!is_ios) {
                                    loc_children.push_back(Row({
                                        .gap = 10.0f,
                                        .children = {
                                            FlexItem(Button({
                                                .label = "Choose Folder",
                                                .height = 44.0f,
                                                .corner_radius = 22.0f,
                                                .color = accent,
                                                .text_color = on_acc,
                                                .on_tap = [&store, accent]() {
                                                    std::thread([&store, accent]() {
                                                        auto res = native::FilePicker::pick_directory();
                                                        if (res.has_value() && !res->empty()) {
                                                            store.set_save_dir(*res);
                                                            showToast("Save folder updated", Icons.folder, accent);
                                                        } else if (!res.has_value() && res.error().domain != ErrorDomain::Cancelled) {
                                                            showToast("Folder picker not available", Icons.info, kMuted);
                                                        }
                                                    }).detach();
                                                }
                                            })),
                                            FlexItem(Button({
                                                .label = "Reset to Downloads",
                                                .height = 44.0f,
                                                .corner_radius = 22.0f,
                                                .color = kSurfaceHi,
                                                .text_color = kText,
                                                .on_tap = [&store, accent]() {
                                                    store.set_save_dir(native::FileSystem::downloads_dir());
                                                    showToast("Reset to Downloads", Icons.folder, accent);
                                                }
                                            }))
                                        }
                                    }));
                                }
                                return Column({
                                    .gap = 10.0f,
                                    .cross_axis = CrossAxisAlignment::Stretch,
                                    .children = std::move(loc_children)
                                });
                            }()
                        }
                    }),
                    Container({
                        .padding = EdgeInsets::all(20.0f),
                        .corner_radius = 18.0f,
                        .border_width = 1.0f,
                        .color = kSurface,
                        .border_color = kBorder,
                        .children = {
                            Column({
                                .gap = 10.0f,
                                .cross_axis = CrossAxisAlignment::Stretch,
                                .children = {
                                    Text("Parallel Transfer Streams", {.font_size = 17.0f, .weight = FontWeight::Bold, .color = kText}),
                                    Text("Send multiple files simultaneously for faster local network speeds.",
                                         {.font_size = 14.0f, .color = kMuted}),
                                    Row({
                                        .gap = 8.0f,
                                        .children = std::move(stream_pills)
                                    })
                                }
                            })
                        }
                    }),
                    [&]() -> Widget {
                        if (!is_desktop_platform(compile_time_platform())) return SizedBox({.height = 0.0f});
                        const bool tray_on = store.minimize_to_tray_on_close();
                        const bool is_mac = (compile_time_platform() == TargetPlatform::MacOS);
                        return Container({
                            .padding = EdgeInsets::all(20.0f),
                            .corner_radius = 18.0f,
                            .border_width = 1.0f,
                            .color = kSurface,
                            .border_color = kBorder,
                            .children = {
                                Row({
                                    .gap = 14.0f,
                                    .cross_axis = CrossAxisAlignment::Center,
                                    .children = {
                                        FlexItem(Column({
                                            .gap = 4.0f,
                                            .cross_axis = CrossAxisAlignment::Stretch,
                                            .children = {
                                                Text(is_mac ? "Minimize to Menu Bar on Close" : "Minimize to System Tray on Close",
                                                     {.font_size = 16.5f, .weight = FontWeight::Bold, .color = kText}),
                                                Text(is_mac
                                                         ? "Keep Infinity running in the top menu bar when closing the window."
                                                         : "Keep Infinity running in the system tray when closing the window.",
                                                     {.font_size = 13.5f, .color = kMuted})
                                            }
                                        })),
                                        GestureDetector(
                                            GestureCallbacks{.on_tap = [&store, tray_on, accent]() {
                                                store.set_minimize_to_tray_on_close(!tray_on);
                                                showToast(!tray_on ? "Minimize to tray enabled" : "Closing window will quit app",
                                                          Icons.check_circle, accent);
                                            }},
                                            Container({
                                                .padding = EdgeInsets::symmetric(16.0f, 9.0f),
                                                .corner_radius = 999.0f,
                                                .border_width = 1.0f,
                                                .color = tray_on ? accent : kSurfaceHi,
                                                .border_color = tray_on ? accent : kBorder,
                                                .children = {
                                                    Text(tray_on ? "On" : "Off", {
                                                        .font_size = 14.0f,
                                                        .weight = FontWeight::Bold,
                                                        .color = tray_on ? on_acc : kText
                                                    })
                                                }
                                            })
                                        )
                                    }
                                })
                            }
                        });
                    }()
                }
            })
        }
    });
}

} // namespace infinity
