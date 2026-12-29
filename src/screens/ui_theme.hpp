#pragma once

#include <pixelzero/base.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace infinity::ui {

using namespace pixelzero;

// Sleek layered dark-mode surfaces (Linear / Arc / Spotify dark depth)
inline constexpr Color kBg        = Color::from_rgb(0x0A0A0C);
inline constexpr Color kSurface   = Color::from_rgb(0x141418);
inline constexpr Color kSurfaceHi = Color::from_rgb(0x1F1F26);
inline constexpr Color kBorder    = Color{255, 255, 255, 20}; // rgba(255,255,255,0.08)
inline constexpr Color kText      = Color::from_rgb(0xF5F5F7);
inline constexpr Color kMuted     = Color::from_rgb(0xB0B1BD);
inline constexpr Color kAccent    = Color::from_rgb(0x1ED760);
inline constexpr Color kSuccess   = Color::from_rgb(0x1ED760);
inline constexpr Color kWarning   = Color::from_rgb(0xFF9F0A);
inline constexpr Color kDanger    = Color::from_rgb(0xFF756E);

inline constexpr float kIconStroke = 1.75f;

inline constexpr std::array<uint32_t, 6> kAvatarColors = {
    0x1ED760, // Emerald
    0x0A84FF, // iOS Blue
    0xA855F7, // Violet
    0xFF9F0A, // Amber
    0xF43F5E, // Rose
    0x00E5FF  // Cyan
};

inline Color accent_of(uint32_t rgb) noexcept {
    return Color::from_rgb(rgb);
}

// High-contrast CTA foreground: deep charcoal (#051A0D) on bright accents, crisp white on deep accents
inline Color on_accent_of(uint32_t rgb) noexcept {
    uint8_t r = static_cast<uint8_t>((rgb >> 16) & 0xFF);
    uint8_t g = static_cast<uint8_t>((rgb >> 8) & 0xFF);
    uint8_t b = static_cast<uint8_t>(rgb & 0xFF);
    float luma = 0.299f * r + 0.587f * g + 0.114f * b;
    return (luma > 135.0f) ? Color::from_rgb(0x051A0D) : Color::from_rgb(0xFFFFFF);
}

inline Widget icon(IconData id, float size, Color color) {
    return Icon(id, {.size = size, .stroke_width = kIconStroke, .color = color});
}

inline Widget FlexItem(Widget child, float flex = 1.0f) {
    return Expanded({.flex = flex, .children = {std::move(child)}});
}

// Human-friendly folder display name (e.g. "/storage/emulated/0/Download" -> "Downloads")
inline std::string friendly_folder_name(const std::string& raw_path) {
    if (raw_path.empty()) return "Downloads";
    std::filesystem::path p(raw_path);
    std::string leaf = p.filename().string();
    if (leaf.empty()) leaf = p.parent_path().filename().string();
    if (leaf == "Download" || leaf == "Downloads") return "Downloads";
    if (leaf == "documents" || leaf == "Documents") return "Documents";
    return leaf.empty() ? "Downloads" : leaf;
}

inline Widget build_logo_badge(const std::string& logo_path, float size, float radius) {
    if (!logo_path.empty()) {
        float inner = std::max(16.0f, size - 8.0f);
        return Container({
            .width = size,
            .height = size,
            .padding = EdgeInsets::all(4.0f),
            .corner_radius = radius,
            .border_width = 0.7f,
            .color = Color::from_rgb(0x000000),
            .border_color = Color{255, 255, 255, 28},
            .children = {
                Center(Widget{
                    .kind = WidgetKind::Container,
                    .width = inner,
                    .height = inner,
                    .corner_radius = std::max(4.0f, radius - 4.0f),
                    .background_color = Color::from_rgb(0x000000),
                    .image_path = logo_path
                })
            }
        });
    }
    return Container({.width = size, .height = size, .corner_radius = radius, .color = kSurfaceHi});
}

inline Widget build_avatar(uint32_t accent_rgb, float size = 54.0f) {
    // A peer may advertise black or a very dark custom color.
    const auto r = (accent_rgb >> 16) & 255;
    const auto g = (accent_rgb >> 8) & 255;
    const auto b = accent_rgb & 255;
    Color c = (3 * r + 6 * g + b < 780) ? Color::from_rgb(0x88CAFF) : Color::from_rgb(accent_rgb);
    return Container({
        .width = size,
        .height = size,
        .corner_radius = size * 0.5f,
        .border_width = 1.75f,
        .color = c.with_alpha(26),
        .border_color = c.with_alpha(165),
        .children = {
            Center(icon(Icons.user, size * 0.45f, c))
        }
    });
}

// Concentric ambient radar rings around a center hero icon/avatar (breathing cleanly on dark canvas)
inline Widget build_radar_hero(Widget center_child, Color ring_color, bool active, float outer_size = 186.0f) {
    float mid_size = outer_size * 0.76f;
    float in_size  = outer_size * 0.54f;
    uint8_t a_out = active ? 22 : 10;
    uint8_t a_mid = active ? 36 : 16;
    uint8_t a_in  = active ? 52 : 22;
    return Container({
        .width = outer_size,
        .height = outer_size,
        .corner_radius = outer_size * 0.5f,
        .border_width = 1.0f,
        .color = ring_color.with_alpha(active ? 10 : 0),
        .border_color = ring_color.with_alpha(a_out),
        .children = {
            Center(Container({
                .width = mid_size,
                .height = mid_size,
                .corner_radius = mid_size * 0.5f,
                .border_width = 1.0f,
                .color = ring_color.with_alpha(active ? 16 : 6),
                .border_color = ring_color.with_alpha(a_mid),
                .children = {
                    Center(Container({
                        .width = in_size,
                        .height = in_size,
                        .corner_radius = in_size * 0.5f,
                        .border_width = 1.0f,
                        .color = ring_color.with_alpha(active ? 22 : 10),
                        .border_color = ring_color.with_alpha(a_in),
                        .children = { Center(std::move(center_child)) }
                    }))
                }
            }))
        }
    });
}

inline Widget build_status_pill(const std::string& label, Color color, bool show_dot = true) {
    std::vector<Widget> kids;
    if (show_dot) {
        kids.push_back(Container({
            .width = 7.0f,
            .height = 7.0f,
            .corner_radius = 3.5f,
            .color = color
        }));
    }
    kids.push_back(Text(label, {.font_size = 13.0f, .weight = FontWeight::SemiBold, .color = color}));
    return Container({
        .padding = EdgeInsets::symmetric(12.0f, 6.0f),
        .corner_radius = 999.0f,
        .border_width = 1.0f,
        .color = color.with_alpha(22),
        .border_color = color.with_alpha(70),
        .children = {
            Row({
                .gap = 6.0f,
                .cross_axis = CrossAxisAlignment::Center,
                .children = std::move(kids)
            })
        }
    });
}

inline Widget build_pill(const std::string& label, Color color) {
    return build_status_pill(label, color, false);
}

inline Widget build_page_header(const std::string& title, const std::string& subtitle,
                                std::optional<Widget> trailing = std::nullopt) {
    std::vector<Widget> row_children;
    row_children.push_back(FlexItem(Column({
        .gap = 3.0f,
        .cross_axis = CrossAxisAlignment::Start,
        .children = {
            Text(title, {.font_size = 28.0f, .weight = FontWeight::Bold, .color = kText}),
            Text(subtitle, {.font_size = 15.0f, .color = kMuted})
        }
    })));
    if (trailing.has_value()) {
        row_children.push_back(std::move(*trailing));
    }
    return Row({
        .gap = 12.0f,
        .cross_axis = CrossAxisAlignment::Center,
        .children = std::move(row_children)
    });
}

} // namespace infinity::ui
