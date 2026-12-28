#include "screens/history_screen.hpp"
#include "screens/ui_theme.hpp"

namespace infinity {

using namespace pixelzero;
using namespace infinity::ui;

Widget build_history_screen(InfinityStore& store) {
    auto list = store.history();

    std::vector<Widget> items;
    std::optional<Widget> clear_btn;
    if (!list.empty()) {
        clear_btn = GestureDetector(
            GestureCallbacks{.on_tap = [&store]() {
                store.clear_history();
                showToast("History cleared", Icons.trash, kMuted);
            }},
            Container({
                .padding = EdgeInsets::symmetric(12.0f, 8.0f),
                .corner_radius = 12.0f,
                .border_width = 1.0f,
                .color = kSurface,
                .border_color = kBorder,
                .children = {
                    Text("Clear", {.font_size = 12.5f, .weight = FontWeight::SemiBold, .color = kDanger})
                }
            })
        );
    }

    items.push_back(build_page_header(
        "History",
        "Recent sent and received transfers",
        std::move(clear_btn)
    ));

    if (list.empty()) {
        items.push_back(Container({
            .padding = EdgeInsets::all(32.0f),
            .corner_radius = 20.0f,
            .border_width = 1.0f,
            .color = kSurface,
            .border_color = kBorder,
            .children = {
                Column({
                    .gap = 10.0f,
                    .cross_axis = CrossAxisAlignment::Center,
                    .children = {
                        Icon(Icons.clock, {.size = 34.0f, .color = kMuted}),
                        Text("No transfers yet", {.font_size = 16.0f, .weight = FontWeight::Bold, .color = kText}),
                        Text("Completed, declined, and cancelled transfers will appear here.",
                             {.font_size = 13.0f, .color = kMuted})
                    }
                })
            }
        }));
    } else {
        for (const auto& e : list) {
            bool is_sent = (e.direction == "Sent");
            Color sc = (e.status == "Completed") ? kSuccess
                     : (e.status == "Declined" || e.status == "Failed") ? kDanger
                     : kWarning;

            items.push_back(Container({
                .padding = EdgeInsets::all(14.0f),
                .corner_radius = 16.0f,
                .border_width = 1.0f,
                .color = kSurface,
                .border_color = kBorder,
                .children = {
                    Row({
                        .gap = 12.0f,
                        .cross_axis = CrossAxisAlignment::Center,
                        .children = {
                            Container({
                                .width = 40.0f,
                                .height = 40.0f,
                                .corner_radius = 12.0f,
                                .color = (is_sent ? kAccent : kSuccess).with_alpha(26),
                                .children = {
                                    Center(Icon(is_sent ? Icons.upload : Icons.download,
                                                {.size = 18.0f, .color = is_sent ? kAccent : kSuccess}))
                                }
                            }),
                            FlexItem(Column({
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
                                         {.font_size = 11.5f, .color = kMuted, .overflow = TextOverflow::Ellipsis, .max_lines = 1})
                                }
                            })),
                            build_pill(e.status, sc)
                        }
                    })
                }
            }));
        }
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
