#pragma once

#include <string>

namespace nao::shell {
    struct RgbaColor {
        float r = 1.0f;
        float g = 1.0f;
        float b = 1.0f;
        float a = 1.0f;
    };

    enum class SlotShape {
        Box,
        Circle
    };

    enum class HoverStyle {
        Pill,
        Outline,
        Corners
    };

    enum class BarBackgroundMode {
        Full,
        Spatial
    };

    struct BottomBarConfig {
        bool enabled = true;
        int height = 60;
        int icon_size = 36;
        int spacing = 14;
        int transparency = 10;

        SlotShape shape = SlotShape::Box;
        HoverStyle hover_style = HoverStyle::Pill;
        BarBackgroundMode background_mode = BarBackgroundMode::Full;

        int circle_segments = 24;
        int hover_padding = 4;
        int corner_length = 7;
        int corner_thickness = 2;
        int accent_height = 3;

        RgbaColor bar_bg{0.07f, 0.09f, 0.13f, 0.90f};
        RgbaColor slot_bg{0.18f, 0.25f, 0.36f, 0.90f};
        RgbaColor slot_hover_bg{0.25f, 0.36f, 0.52f, 0.96f};
        RgbaColor hover_fill{0.30f, 0.52f, 0.85f, 0.26f};
        RgbaColor hover_accent{0.48f, 0.76f, 1.00f, 0.95f};
        RgbaColor corner_color{0.55f, 0.82f, 1.00f, 0.98f};
    };

    BottomBarConfig load_bottom_bar_config(const std::string& path);
} // namespace nao::shell