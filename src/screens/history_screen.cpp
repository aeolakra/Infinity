#include "screens/history_screen.hpp"
#include "screens/ui_theme.hpp"

namespace infinity {

using namespace pixelzero;
using namespace infinity::ui;

namespace {
int g_history_filter = 0; // 0 = All, 1 = Sent, 2 = Received
} // namespace

Widget build_history_screen(InfinityStore& store) {
    auto all_list = store.history();
    Color accent = accent_of(store.avatar_color());
    Color on_acc = on_accent_of(store.avatar_color());

    std::optional<Widget> clear_btn;
    if (!all_list.empty()) {
        clear_btn = GestureDetector(
            GestureCallbacks{.on_tap = [&store]() {
                store.clear_history();
                showToast("History cleared", Icons.trash, kMuted);
            }},
            Container({
                .padding = EdgeInsets::symmetric(14.0f, 8.0f),
                .corner_radius = 999.0f,
                .border_width = 1.0f,
                .color = kSurface,
                .border_color = kBorder,
                .children = {
                    Text("Clear", {.font_size = 12.5f, .weight = FontWeight::SemiBold, .color = kDanger})
                }
            })
        );
    }

    if (all_list.empty()) {
        return Padding({
            .padding = EdgeInsets::all(20.0f),
            .children = {
                Column({
                    .gap = 16.0f,
                    .cross_axis = CrossAxisAlignment::Stretch,
                    .children = {
                        build_page_header("History", "Recent sent and received transfers"),
                        FlexItem(Center(Column({
                            .gap = 12.0f,
                            .cross_axis = CrossAxisAlignment::Center,
                            .children = {
                                Container({
                                    .width = 72.0f,
                                    .height = 72.0f,
                                    .corner_radius = 36.0f,
                                    .border_width = 1.0f,
                                    .color = accent.with_alpha(18),
                                    .border_color = accent.with_alpha(44),
                                    .children = { Center(icon(Icons.clock, 28.0f, accent)) }
                                }),
                                Text("No transfers yet", {.font_size = 17.0f, .weight = FontWeight::Bold, .color = kText}),
                                Text("Completed, declined, and cancelled transfers will appear here.",
                                     {.font_size = 13.5f, .color = kMuted})
                            }
                        })))
                    }
                })
            }
        });
    }

    // Segmented Filter Bar (All | Sent | Received)
    auto seg_chip = [&](const char* lbl, int idx) {
        bool active = (g_history_filter == idx);
        return FlexItem(GestureDetector(
            GestureCallbacks{.on_tap = [idx]() {
                g_history_filter = idx;
                Navigator::request_rebuild();
            }},
            Container({
                .height = 36.0f,
                .corner_radius = 18.0f,
                .color = active ? accent : Color{0, 0, 0, 0},
                .children = {
                    Center(Text(lbl, {
                        .font_size = 12.5f,
                        .weight = FontWeight::Bold,
                        .color = active ? on_acc : kMuted
                    }))
                }
            })
        ));
    };

    std::vector<Widget> items;
    items.push_back(build_page_header(
        "History",
        "Recent sent and received transfers",
        std::move(clear_btn)
    ));
    items.push_back(Container({
        .padding = EdgeInsets::all(4.0f),
        .corner_radius = 22.0f,
        .border_width = 1.0f,
        .color = kSurface,
        .border_color = kBorder,
        .children = {
            Row({
                .gap = 4.0f,
                .children = {
                    seg_chip("All", 0),
                    seg_chip("Sent", 1),
                    seg_chip("Received", 2)
                }
            })
        }
    }));

    for (const auto& e : all_list) {
        bool is_sent = (e.direction == "Sent");
        if (g_history_filter == 1 && !is_sent) continue;
        if (g_history_filter == 2 && is_sent) continue;

        bool is_done = (e.status == "Completed");
        Color sc = is_done ? accent
                 : (e.status == "Declined" || e.status == "Failed") ? kDanger
                 : kWarning;

        std::string spath = e.saved_path;
        std::vector<Widget> row_kids;
        row_kids.push_back(Container({
            .width = 40.0f,
            .height = 40.0f,
            .corner_radius = 12.0f,
            .color = accent.with_alpha(24),
            .children = {
                Center(icon(is_sent ? Icons.upload : Icons.download, 18.0f, accent))
            }
        }));
        row_kids.push_back(FlexItem(Column({
            .gap = 3.0f,
            .cross_axis = CrossAxisAlignment::Start,
            .children = {
                Text(e.filename, {
                    .font_size = 14.0f,
                    .weight = FontWeight::SemiBold,
                    .color = kText,
                    .overflow = TextOverflow::Ellipsis,
                    .max_lines = 1
                }),
                Text(e.direction + "  |  " + e.peer_name + "  |  " +
                         net::format_bytes(e.size_bytes) + "  |  " + e.timestamp,
                     {.font_size = 12.0f, .color = kMuted, .overflow = TextOverflow::Ellipsis, .max_lines = 1})
            }
        })));
        if (is_done && !spath.empty()) {
            row_kids.push_back(GestureDetector(
                GestureCallbacks{.on_tap = [spath]() {
                    (void)native::FileSystem::reveal_in_explorer(spath);
                }},
                Container({
                    .padding = EdgeInsets::all(8.0f),
                    .corner_radius = 999.0f,
                    .color = kSurfaceHi,
                    .children = { icon(Icons.folder, 15.0f, kText) }
                })
            ));
        }
        row_kids.push_back(build_pill(e.status, sc));

        Widget card = Container({
            .padding = EdgeInsets::all(14.0f),
            .corner_radius = 16.0f,
            .border_width = 1.0f,
            .color = kSurface,
            .border_color = kBorder,
            .children = {
                Row({
                    .gap = 10.0f,
                    .cross_axis = CrossAxisAlignment::Center,
                    .children = std::move(row_kids)
                })
            }
        });

        if (is_done && !spath.empty()) {
            card = GestureDetector(
                GestureCallbacks{.on_tap = [spath]() {
                    (void)native::FileSystem::open_file(spath);
                }},
                std::move(card)
            );
        }
        items.push_back(std::move(card));
    }

    return ScrollView({
        .key = "history_scroll",
        .padding = EdgeInsets::all(20.0f),
        .children = {
            Column({
                .gap = 14.0f,
                .cross_axis = CrossAxisAlignment::Stretch,
                .children = std::move(items)
            })
        }
    });
}

} // namespace infinity
