#pragma once

#include <pixelzero/base.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>

namespace infinity::ui {

using namespace pixelzero;

// Apple HIG dark palette (#0B0B0D canvas, #1C1C1E secondary grouped surface, hairline separators)
inline constexpr Color kBg        = Color::from_rgb(0x0B0B0D);
inline constexpr Color kSurface   = Color::from_rgb(0x1C1C1E);
inline constexpr Color kSurfaceHi = Color::from_rgb(0x2C2C2E);
inline constexpr Color kBorder    = Color{255, 255, 255, 18};
inline constexpr Color kText      = Color::from_rgb(0xFFFFFF);
inline constexpr Color kMuted     = Color::from_rgb(0x8E8E93);
inline constexpr Color kAccent    = Color::from_rgb(0x1ED760);
inline constexpr Color kSuccess   = Color::from_rgb(0x1ED760);
inline constexpr Color kWarning   = Color::from_rgb(0xFF9F0A);
inline constexpr Color kDanger    = Color::from_rgb(0xFF453A);

inline constexpr std::array<uint32_t, 6> kAvatarColors = {
    0x1ED760, // Emerald
    0x0A84FF, // iOS Blue
    0xA855F7, // Violet
    0xFF9F0A, // Amber
    0xF43F5E, // Rose
    0x00E5FF  // Cyan
};

// Dynamic user-selected accent color & high-contrast foreground text color
inline Color accent_of(uint32_t rgb) noexcept {
    return Color::from_rgb(rgb);
}

inline Color on_accent_of(uint32_t rgb) noexcept {
    uint8_t r = static_cast<uint8_t>((rgb >> 16) & 0xFF);
    uint8_t g = static_cast<uint8_t>((rgb >> 8) & 0xFF);
    uint8_t b = static_cast<uint8_t>(rgb & 0xFF);
    float luma = 0.299f * r + 0.587f * g + 0.114f * b;
    return (luma > 150.0f) ? Color::from_rgb(0x0B0B0D) : Color::from_rgb(0xFFFFFF);
}

inline Widget FlexItem(Widget child, float flex = 1.0f) {
    return Expanded({.flex = flex, .children = {std::move(child)}});
}

// Local 1:1 brand logo rendered cleanly via Widget::image_path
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
            .border_color = Color{255, 255, 255, 34},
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
    Color c = Color::from_rgb(accent_rgb);
    return Container({
        .width = size,
        .height = size,
        .corner_radius = size * 0.5f,
        .border_width = 2.0f,
        .color = c.with_alpha(30),
        .border_color = c.with_alpha(190),
        .children = {
            Center(Icon(Icons.user, {.size = size * 0.46f, .color = c}))
        }
    });
}

inline Widget build_pill(const std::string& label, Color color) {
    return Container({
        .padding = EdgeInsets::symmetric(10.0f, 5.0f),
        .corner_radius = 999.0f,
        .border_width = 1.0f,
        .color = color.with_alpha(26),
        .border_color = color.with_alpha(95),
        .children = {
            Text(label, {.font_size = 11.5f, .weight = FontWeight::Bold, .color = color})
        }
    });
}

inline Widget build_page_header(const std::string& title, const std::string& subtitle,
                                std::optional<Widget> trailing = std::nullopt) {
    std::vector<Widget> row_children;
    row_children.push_back(FlexItem(Column({
        .gap = 3.0f,
        .cross_axis = CrossAxisAlignment::Start,
        .children = {
            Text(title, {.font_size = 25.0f, .weight = FontWeight::Bold, .color = kText}),
            Text(subtitle, {.font_size = 14.0f, .color = kMuted})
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
