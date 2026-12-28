#pragma once

#include <pixelzero/base.hpp>

#include <array>
#include <cstdint>
#include <string>

namespace infinity::ui {

using namespace pixelzero;

inline constexpr Color kBg        = Color::from_rgb(0x090A0D);
inline constexpr Color kSurface   = Color::from_rgb(0x13151B);
inline constexpr Color kSurfaceHi = Color::from_rgb(0x1B1E27);
inline constexpr Color kBorder    = Color::from_rgb(0x252936);
inline constexpr Color kText      = Color::from_rgb(0xF5F7FA);
inline constexpr Color kMuted     = Color::from_rgb(0x8F96A6);
inline constexpr Color kAccent    = Color::from_rgb(0x00E5FF);
inline constexpr Color kSuccess   = Color::from_rgb(0x22C55E);
inline constexpr Color kWarning   = Color::from_rgb(0xF59E0B);
inline constexpr Color kDanger    = Color::from_rgb(0xEF4444);

inline constexpr std::array<uint32_t, 6> kAvatarColors = {
    0x00E5FF, // Electric Cyan
    0x6366F1, // Indigo
    0x22C55E, // Emerald
    0xA855F7, // Violet
    0xF59E0B, // Amber
    0xF43F5E  // Rose
};

inline Widget FlexItem(Widget child, float flex = 1.0f) {
    return Expanded({.flex = flex, .children = {std::move(child)}});
}

inline Widget build_logo_badge(const std::string& logo_path, float size, float radius) {
    if (!logo_path.empty()) {
        return CachedNetworkImage({
            .url = logo_path,
            .width = size,
            .height = size,
            .corner_radius = radius,
            .fallback_start = Color::from_rgb(0x000000),
            .fallback_end = Color::from_rgb(0x000000),
            .fallback_icon = Icons.wifi
        });
    }
    return Container({.width = size, .height = size, .corner_radius = radius, .color = kSurfaceHi});
}

inline Widget build_avatar(uint32_t accent_rgb, float size = 56.0f) {
    Color c = Color::from_rgb(accent_rgb);
    return Container({
        .width = size,
        .height = size,
        .corner_radius = size * 0.5f,
        .border_width = 2.0f,
        .color = c.with_alpha(36),
        .border_color = c.with_alpha(190),
        .children = {
            Center(Icon(Icons.user, {.size = size * 0.48f, .color = c}))
        }
    });
}

inline Widget build_pill(const std::string& label, Color color) {
    return Container({
        .padding = EdgeInsets::symmetric(10.0f, 5.0f),
        .corner_radius = 999.0f,
        .border_width = 1.0f,
        .color = color.with_alpha(28),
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
            Text(title, {.font_size = 24.0f, .weight = FontWeight::Bold, .color = kText}),
            Text(subtitle, {.font_size = 13.0f, .color = kMuted})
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
