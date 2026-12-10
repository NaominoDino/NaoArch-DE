#pragma once

#include "compositor/views/settings_window_shader.hpp"
#include "model/shell_layout.hpp"
#include "render/font_atlas.hpp"

#include <memory>

namespace nao::shell {
    enum class WindowControlAction {
        None,
        Minimize,
        ToggleFullscreen,
        Close,
        DragTitleBar
    };

    struct WindowControlBarLayout {
        nao::model::Rect bar{};
        nao::model::Rect minimize{};
        nao::model::Rect fullscreen{};
        nao::model::Rect close{};
    };

    struct WindowControlBarStyle {
        int height = 32;
        int button_width = 36;
        int button_gap = 4;
        int right_padding = 6;
        RgbaColor bar_bg{0.08f, 0.10f, 0.15f, 0.98f};
        RgbaColor border_color{0.22f, 0.28f, 0.38f, 0.95f};
        RgbaColor button_bg{0.15f, 0.20f, 0.28f, 0.90f};
        RgbaColor button_hover_bg{0.24f, 0.32f, 0.45f, 0.95f};
        RgbaColor close_hover_bg{0.78f, 0.22f, 0.26f, 0.98f};
        RgbaColor glyph_color{0.92f, 0.95f, 0.98f, 1.00f};
    };

    WindowControlBarLayout compute_window_control_bar_layout(
        const nao::model::Rect& window_bounds,
        const WindowControlBarStyle& style = {}
    ) noexcept;

    WindowControlAction hit_test_window_control_bar(
        double px,
        double py,
        const nao::model::Rect& window_bounds,
        const WindowControlBarStyle& style = {}
    ) noexcept;

    void draw_window_control_bar(
        int screen_w,
        int screen_h,
        const nao::model::Rect& window_bounds,
        const SettingsWindowShader& shader,
        bool is_fullscreen,
        WindowControlAction hovered_action = WindowControlAction::None,
        const nao::render::FontAtlas* font_atlas = nullptr,
        const WindowControlBarStyle& style = {}
    );
} // namespace nao::shell