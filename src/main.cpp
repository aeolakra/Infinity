#include "screens/devices_screen.hpp"
#include "screens/group_screen.hpp"
#include "screens/history_screen.hpp"
#include "screens/onboarding_screen.hpp"
#include "screens/receive_screen.hpp"
#include "screens/send_screen.hpp"
#include "screens/settings_screen.hpp"
#include "screens/transfer_screen.hpp"
#include "screens/ui_theme.hpp"
#include "state/infinity_store.hpp"

#include <pixelzero/base.hpp>

namespace {

using namespace pixelzero;
using namespace infinity;
using namespace infinity::ui;

Widget build_nav_item(IconData ic, const std::string& label, bool active,
                      Color accent, std::function<void()> on_tap, bool vertical_rail) {
    Color fg = active ? accent : kMuted;
    Widget icon_holder = active
        ? Container({
              .padding = EdgeInsets::symmetric(14.0f, 5.0f),
              .corner_radius = 999.0f,
              .color = accent.with_alpha(28),
              .children = { Center(icon(ic, 20.0f, fg)) }
          })
        : Container({
              .padding = EdgeInsets::symmetric(14.0f, 5.0f),
              .corner_radius = 999.0f,
              .color = Color{0, 0, 0, 0},
              .children = { Center(icon(ic, 20.0f, fg)) }
          });

    Widget item = GestureDetector(
        GestureCallbacks{.on_tap = std::move(on_tap)},
        Container({
            .height = vertical_rail ? 60.0f : 58.0f,
            .padding = EdgeInsets::symmetric(2.0f, 4.0f),
            .corner_radius = 12.0f,
            .color = Color{0, 0, 0, 0},
            .children = {
                Center(Column({
                    .gap = 3.0f,
                    .cross_axis = CrossAxisAlignment::Center,
                    .children = {
                        std::move(icon_holder),
                        Text(label, {
                            .font_size = 12.0f,
                            .weight = active ? FontWeight::Bold : FontWeight::Medium,
                            .color = active ? kText : kMuted
                        })
                    }
                }))
            }
        })
    );
    item.jelly_press = true;
    return item;
}

Widget build_main_shell(InfinityStore& store) {
    if (store.in_transfer_view()) {
        return build_transfer_screen(store);
    }
    const auto mq = MediaQuery::of();
    bool use_rail = mq.is_tablet() || mq.is_desktop() || mq.is_landscape();
    Color accent = accent_of(store.avatar_color());

    Widget active_page;
    switch (store.active_tab()) {
        case NavTab::Receive:  active_page = build_receive_screen(store); break;
        case NavTab::Send:     active_page = build_send_screen(store); break;
        case NavTab::Group:    active_page = build_group_screen(store); break;
        case NavTab::Devices:  active_page = build_devices_screen(store); break;
        case NavTab::History:  active_page = build_history_screen(store); break;
        case NavTab::Settings: active_page = build_settings_screen(store); break;
    }

    auto make_tabs = [&](bool rail) -> std::vector<Widget> {
        auto tab = [&](IconData ic, const char* lbl, NavTab t) {
            Widget w = build_nav_item(ic, lbl, store.active_tab() == t, accent, [&store, t]() {
                store.set_active_tab(t);
            }, rail);
            return rail ? std::move(w) : FlexItem(std::move(w));
        };
        std::vector<Widget> list;
        list.push_back(tab(Icons.download, "Receive", NavTab::Receive));
        list.push_back(tab(Icons.send,     "Send",    NavTab::Send));
        list.push_back(tab(Icons.users,    "Group",   NavTab::Group));
        list.push_back(tab(Icons.shield,   "Devices", NavTab::Devices));
        list.push_back(tab(Icons.clock,    "History", NavTab::History));
        if (rail) {
            list.push_back(tab(Icons.settings, "Settings", NavTab::Settings));
        }
        return list;
    };

    Widget mobile_header = Padding({
        .padding = EdgeInsets{.left = 20.0f, .top = 10.0f, .right = 20.0f, .bottom = 4.0f},
        .children = {
            Row({
                .cross_axis = CrossAxisAlignment::Center,
                .children = {
                    build_logo_badge(store.logo_path(), 34.0f, 9.0f),
                    SizedBox({.width = 10.0f, .height = 1.0f}),
                    Text("Infinity", {.font_size = 20.0f, .weight = FontWeight::Bold, .color = kText}),
                    Spacer(),
                    GestureDetector(
                        GestureCallbacks{.on_tap = [&store]() { store.set_active_tab(NavTab::Settings); }},
                        Container({
                            .width = 36.0f,
                            .height = 36.0f,
                            .corner_radius = 18.0f,
                            .border_width = 1.0f,
                            .color = store.active_tab() == NavTab::Settings ? accent.with_alpha(30) : kSurface,
                            .border_color = store.active_tab() == NavTab::Settings ? accent : kBorder,
                            .children = { Center(icon(Icons.settings, 18.0f, store.active_tab() == NavTab::Settings ? accent : kText)) }
                        })
                    )
                }
            })
        }
    });

    Widget shell;
    if (use_rail) {
        std::vector<Widget> rail_items;
        rail_items.push_back(Padding({
            .padding = EdgeInsets{.top = 12.0f, .bottom = 14.0f},
            .children = { Center(build_logo_badge(store.logo_path(), 38.0f, 10.0f)) }
        }));
        for (auto& t : make_tabs(true)) rail_items.push_back(std::move(t));

        shell = SafeArea(Row({
            .cross_axis = CrossAxisAlignment::Stretch,
            .children = {
                Container({
                    .width = 82.0f,
                    .padding = EdgeInsets::symmetric(6.0f, 10.0f),
                    .border_width = 1.0f,
                    .color = Color::from_rgb(0x0E0E12),
                    .border_color = kBorder,
                    .children = {
                        Column({
                            .gap = 6.0f,
                            .cross_axis = CrossAxisAlignment::Stretch,
                            .children = std::move(rail_items)
                        })
                    }
                }),
                FlexItem(Container({
                    .color = kBg,
                    .children = { std::move(active_page) }
                }))
            }
        }));
    } else {
        const auto ins = PlatformInsets::get();
        const float nav_bottom_pad = (ins.keyboard_height > 1.0f) ? 6.0f : std::max(10.0f, ins.bottom);
        shell = SafeArea(Column({
            .cross_axis = CrossAxisAlignment::Stretch,
            .children = {
                std::move(mobile_header),
                FlexItem(Container({
                    .color = kBg,
                    .children = { std::move(active_page) }
                })),
                Container({
                    .padding = EdgeInsets{.left = 6.0f, .top = 6.0f, .right = 6.0f, .bottom = nav_bottom_pad},
                    .border_width = 1.0f,
                    .color = Color::from_rgb(0x0E0E12),
                    .border_color = kBorder,
                    .children = {
                        Row({
                            .cross_axis = CrossAxisAlignment::Center,
                            .children = make_tabs(false)
                        })
                    }
                })
            }
        }), /*top=*/true, /*bottom=*/false);
    }

    if (store.has_pending_offer()) {
        return Stack({
            std::move(shell),
            build_incoming_offer_overlay(store)
        }, "infinity_root_stack");
    }
    return shell;
}

ExpressiveApp create_infinity_app() {
    FrameProfiler::instance().set_enabled(false);
    GlassSystemConfig::set_auto_adaptive(false);
    GlassSystemConfig::set_enabled(false);

    auto& store = Provider<InfinityStore>::of();
    store.add_listener([]() {
        Navigator::request_rebuild();
    });
    native::AppLifecycle::add_listener([&store](native::LifecycleEvent ev) {
        if (ev == native::LifecycleEvent::Terminate) {
            store.shutdown();
        }
    });

    auto handle_shared_files = [&store](const std::vector<std::string>& paths) {
        if (paths.empty()) return;
        store.set_staged_files(paths);
        store.set_active_tab(NavTab::Send);
        store.engine().start_discovery();
        platform::SystemTray::trigger_activate();
        Navigator::request_rebuild();
        showToast(std::to_string(paths.size()) + " file(s) ready — tap a device to send",
                  Icons.send, accent_of(store.avatar_color()));
    };
    native::Share::on_incoming_files(handle_shared_files);
    if (auto initial_files = native::Share::take_initial_incoming_files(); !initial_files.empty()) {
        handle_shared_files(initial_files);
    }

    std::string initial = store.is_profile_configured() ? "/" : "/onboarding";

    return ExpressiveApp{
        .title = "Infinity",
        .theme = ExpressiveTheme::dark(),
        .system_chrome = SystemChromeConfig{
            .ui_mode = SystemUiMode::ImmersiveSticky,
            .overlay_style = SystemUiOverlayStyle::light()
        },
        .window = DesktopWindowOptions{
            .width = 1280,
            .height = 720,
            .min_width = 1280,
            .min_height = 720,
            .max_width = 1280,
            .max_height = 720,
            .fullscreen = false,
            .resizable = false,
            .title_bar = TitleBarStyle::CustomDefault,
            .title_bar_title = "Infinity",
            .title_bar_icon_path = store.logo_path(),
            .minimize_to_tray_on_close = is_desktop_platform(compile_time_platform()) && store.minimize_to_tray_on_close(),
            .enable_system_tray = is_desktop_platform(compile_time_platform()),
            .tray_tooltip = "Infinity (Receiving in background)",
            .tray_menu = {
                TrayMenuItem{.id = "open",     .label = "Open Infinity", .on_click = []() { platform::SystemTray::trigger_activate(); }},
                TrayMenuItem{.id = "sep1",     .is_separator = true},
                TrayMenuItem{.id = "receive",  .label = "Receive",       .on_click = []() {
                    platform::SystemTray::trigger_activate();
                    Provider<InfinityStore>::of().set_active_tab(NavTab::Receive);
                }},
                TrayMenuItem{.id = "send",     .label = "Send",          .on_click = []() {
                    platform::SystemTray::trigger_activate();
                    Provider<InfinityStore>::of().set_active_tab(NavTab::Send);
                }},
                TrayMenuItem{.id = "group",    .label = "Group Sharing", .on_click = []() {
                    platform::SystemTray::trigger_activate();
                    Provider<InfinityStore>::of().set_active_tab(NavTab::Group);
                }},
                TrayMenuItem{.id = "devices",  .label = "Devices",       .on_click = []() {
                    platform::SystemTray::trigger_activate();
                    Provider<InfinityStore>::of().set_active_tab(NavTab::Devices);
                }},
                TrayMenuItem{.id = "sep2",     .is_separator = true},
                TrayMenuItem{.id = "quit",     .label = "Quit Infinity", .on_click = []() {
                    Provider<InfinityStore>::of().shutdown();
                    platform::SystemTray::hide();
                    std::exit(0);
                }}
            }
        },
        .initial_route = initial,
        .routes = {
            {"/onboarding", [](const RouteArgs&) { return build_onboarding_screen(Provider<InfinityStore>::of()); }},
            {"/",           [](const RouteArgs&) { return build_main_shell(Provider<InfinityStore>::of()); }},
            {"/transfer",   [](const RouteArgs&) { return build_transfer_screen(Provider<InfinityStore>::of()); }}
        },
        .builder = [](Widget active_screen) {
            return Scaffold({
                .body = std::move(active_screen),
                .background_color = kBg
            });
        }
    };
}

} // namespace

PIXELZERO_RUN_APP(create_infinity_app);
