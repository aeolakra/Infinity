#include "screens/settings_screen.hpp"
#include "screens/ui_theme.hpp"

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

    std::vector<Widget> swatches;
    for (uint32_t rgb : kAvatarColors) {
        bool sel = (rgb == g_settings_color);
        Color c = Color::from_rgb(rgb);
        swatches.push_back(GestureDetector(
            GestureCallbacks{.on_tap = [&store, rgb]() {
                g_settings_color = rgb;
                store.save_profile(g_settings_name.empty() ? store.user_name() : g_settings_name, rgb);
                showToast("Accent color updated", Icons.palette, Color::from_rgb(rgb));
            }},
            Container({
                .width = sel ? 34.0f : 28.0f,
                .height = sel ? 34.0f : 28.0f,
                .corner_radius = 17.0f,
                .border_width = sel ? 2.5f : 0.0f,
                .color = c,
                .border_color = kText,
                .children = sel ? std::vector<Widget>{Center(Icon(Icons.check, {.size = 15.0f, .color = on_accent_of(rgb)}))}
                                : std::vector<Widget>{}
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

    return ScrollView({
        .key = "settings_scroll",
        .padding = EdgeInsets::all(20.0f),
        .children = {
            Column({
                .gap = 18.0f,
                .cross_axis = CrossAxisAlignment::Stretch,
                .children = {
                    build_page_header("Settings", "Identity, Downloads folder, and multi-stream performance"),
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
                                    Text("Discoverable Profile", {.font_size = 16.0f, .weight = FontWeight::Bold, .color = kText}),
                                    build_avatar(g_settings_color, 76.0f),
                                    Row({
                                        .gap = 12.0f,
                                        .main_axis = MainAxisAlignment::Center,
                                        .cross_axis = CrossAxisAlignment::Center,
                                        .children = std::move(swatches)
                                    }),
                                    Column({
                                        .gap = 8.0f,
                                        .cross_axis = CrossAxisAlignment::Stretch,
                                        .children = {
                                            Text("Discoverable Name", {.font_size = 13.0f, .weight = FontWeight::SemiBold, .color = kMuted}),
                                            TextField({
                                                .key = "settings_name_input",
                                                .text = g_settings_name,
                                                .placeholder = "Your LAN name",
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
                            Column({
                                .gap = 10.0f,
                                .cross_axis = CrossAxisAlignment::Stretch,
                                .children = {
                                    Text("Default Save Location", {.font_size = 15.0f, .weight = FontWeight::Bold, .color = kText}),
                                    Text(store.save_dir(), {.font_size = 13.0f, .color = accent}),
                                    Text("Incoming files stream via temporary .infinity.part files and commit atomically to your Downloads folder (or Files app Documents on iOS).",
                                         {.font_size = 12.0f, .color = kMuted}),
                                    Row({
                                        .gap = 10.0f,
                                        .children = {
                                            FlexItem(Button({
                                                .label = "Choose Folder",
                                                .height = 44.0f,
                                                .corner_radius = 22.0f,
                                                .color = accent,
                                                .text_color = on_acc,
                                                .on_tap = [&store, accent]() {
                                                    auto res = native::FilePicker::pick_directory();
                                                    if (res.has_value() && !res->empty()) {
                                                        store.set_save_dir(*res);
                                                        showToast("Save folder updated", Icons.folder, accent);
                                                    } else if (!res.has_value() && res.error().domain != ErrorDomain::Cancelled) {
                                                        showToast("Folder picker not available on this OS", Icons.info, kMuted);
                                                    }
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
                                                    showToast("Reset to Downloads folder", Icons.folder, accent);
                                                }
                                            }))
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
                            Column({
                                .gap = 10.0f,
                                .cross_axis = CrossAxisAlignment::Stretch,
                                .children = {
                                    Text("Multi-File Parallel Streams", {.font_size = 15.0f, .weight = FontWeight::Bold, .color = kText}),
                                    Text("Opens multiple concurrent TCP data streams when sending multi-file batches for maximum LAN throughput.",
                                         {.font_size = 12.0f, .color = kMuted}),
                                    Row({
                                        .gap = 8.0f,
                                        .children = std::move(stream_pills)
                                    })
                                }
                            })
                        }
                    })
                }
            })
        }
    });
}

} // namespace infinity
