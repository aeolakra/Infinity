#include "screens/onboarding_screen.hpp"
#include "screens/ui_theme.hpp"

namespace infinity {

using namespace pixelzero;
using namespace infinity::ui;

namespace {
std::string g_name_draft;
uint32_t g_color_draft = 0x1ED760;
bool g_draft_init = false;
} // namespace

Widget build_onboarding_screen(InfinityStore& store) {
    if (!g_draft_init) {
        g_draft_init = true;
        auto dev = native::DeviceInfo::get();
        g_name_draft = store.user_name();
        if (g_name_draft.empty()) {
            g_name_draft = dev.device_model.empty() ? (dev.os_name + " Device") : dev.device_model;
        }
        g_color_draft = store.avatar_color();
    }

    auto submit = [&store]() {
        if (g_name_draft.empty()) {
            showToast("Please enter a display name", Icons.alert_triangle, kWarning);
            return;
        }
        store.save_profile(g_name_draft, g_color_draft);
        Navigator::push_replacement("/");
    };

    std::vector<Widget> swatches;
    for (uint32_t rgb : kAvatarColors) {
        bool selected = (rgb == g_color_draft);
        Color c = Color::from_rgb(rgb);
        swatches.push_back(GestureDetector(
            GestureCallbacks{.on_tap = [rgb]() {
                g_color_draft = rgb;
                Navigator::request_rebuild();
            }},
            Container({
                .width = 44.0f,
                .height = 44.0f,
                .children = {Center(Container({
                    .width = selected ? 34.0f : 28.0f,
                    .height = selected ? 34.0f : 28.0f,
                    .corner_radius = 17.0f,
                    .border_width = selected ? 2.5f : 0.0f,
                    .color = c,
                    .border_color = kText,
                    .children = selected ? std::vector<Widget>{Center(Icon(Icons.check, {.size = 15.0f, .color = kBg}))}
                                         : std::vector<Widget>{}
                }))}
            })
        ));
    }

    const auto mq = MediaQuery::of();
    const float card_w = std::min(420.0f, std::max(300.0f, mq.width - 36.0f));
    const float inset = mq.width < 360.0f ? 16.0f : 24.0f;
    const float inner_w = card_w - 2 * inset;

    return SafeArea(
        Container({
            .color = kBg,
            .children = {
                Center(
                    Container({
                        .width = card_w,
                        .padding = EdgeInsets::all(inset),
                        .corner_radius = 24.0f,
                        .border_width = 1.0f,
                        .color = kSurface,
                        .border_color = kBorder,
                        .children = {
                            Column({
                                .gap = 18.0f,
                                .cross_axis = CrossAxisAlignment::Center,
                                .children = {
                                    build_logo_badge(store.logo_path(), 60.0f, 16.0f),
                                    Column({
                                        .gap = 6.0f,
                                        .cross_axis = CrossAxisAlignment::Center,
                                        .children = {
                                            Text("Welcome to Infinity", {
                                                .font_size = 24.0f,
                                                .weight = FontWeight::Bold,
                                                .color = kText
                                            }),
                                            Text("Choose how nearby devices see you.", {
                                                .font_size = 13.5f,
                                                .color = kMuted
                                            })
                                        }
                                    }),
                                    build_avatar(g_color_draft, 84.0f),
                                    Row({
                                        .gap = 0.0f,
                                        .main_axis = MainAxisAlignment::Center,
                                        .cross_axis = CrossAxisAlignment::Center,
                                        .children = std::move(swatches)
                                    }),
                                    Column({
                                        .gap = 8.0f,
                                        .cross_axis = CrossAxisAlignment::Stretch,
                                        .children = {
                                            Text("Device name", {
                                                .font_size = 12.5f,
                                                .weight = FontWeight::SemiBold,
                                                .color = kMuted
                                            }),
                                            TextField({
                                                .key = "onboarding_name_input",
                                                .text = g_name_draft,
                                                .placeholder = "e.g. My laptop",
                                                .leading_icon = Icons.user,
                                                .width = inner_w,
                                                .on_changed = [](const std::string& v) {
                                                    g_name_draft = v;
                                                },
                                                .on_submit = [submit](const std::string& v) {
                                                    g_name_draft = v;
                                                    submit();
                                                }
                                            })
                                        }
                                    }),
                                    Button({
                                        .label = "Continue",
                                        .width = inner_w,
                                        .height = 48.0f,
                                        .corner_radius = 24.0f,
                                        .color = Color::from_rgb(g_color_draft),
                                        .text_color = on_accent_of(g_color_draft),
                                        .on_tap = submit
                                    })
                                }
                            })
                        }
                    })
                )
            }
        })
    );
}

} // namespace infinity
