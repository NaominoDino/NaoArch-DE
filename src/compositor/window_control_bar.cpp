#include "compositor/window_control_bar.hpp"

#include <algorithm>

namespace nao::shell {
    WindowControlBarLayout compute_window_control_bar_layout(
        const nao::model::Rect& window_bounds,
        const WindowControlBarStyle& style
    ) noexcept {
        WindowControlBarLayout out{};
        if (window_bounds.w <= 0 || window_bounds.h <= 0 || style.height <= 0) {
            return out;
        }

        const int bar_h = std::min(style.height, window_bounds.h);
        out.bar = nao::model::Rect{window_bounds.x, window_bounds.y, window_bounds.w, bar_h};

        const int btn_h = std::max(14, bar_h - 8);
        const int btn_y = window_bounds.y + (bar_h - btn_h) / 2;
        const int btn_w = std::min(style.button_width, std::max(16, window_bounds.w / 6));

        int cur_x = window_bounds.x + window_bounds.w - style.right_padding;
        auto take_button = [&](nao::model::Rect& rect) {
            cur_x -= btn_w;
            rect = nao::model::Rect{cur_x, btn_y, btn_w, btn_h};
            cur_x -= style.button_gap;
        };

        take_button(out.close);
        take_button(out.fullscreen);
        take_button(out.minimize);
        return out;
    }

    WindowControlAction hit_test_window_control_bar(
        double px,
        double py,
        const nao::model::Rect& window_bounds,
        const WindowControlBarStyle& style
    ) noexcept {
        const WindowControlBarLayout layout = compute_window_control_bar_layout(window_bounds, style);
        if (!layout.bar.contains(px, py)) {
            return WindowControlAction::None;
        }
        if (layout.close.contains(px, py)) {
            return WindowControlAction::Close;
        }
        if (layout.fullscreen.contains(px, py)) {
            return WindowControlAction::ToggleFullscreen;
        }
        if (layout.minimize.contains(px, py)) {
            return WindowControlAction::Minimize;
        }
        return WindowControlAction::DragTitleBar;
    }

    void draw_window_control_bar(
        int screen_w,
        int screen_h,
        const nao::model::Rect& window_bounds,
        const SettingsWindowShader& shader,
        bool is_fullscreen,
        WindowControlAction hovered_action,
        const nao::render::FontAtlas* font_atlas,
        const WindowControlBarStyle& style
    ) {
        if (!shader.valid() || window_bounds.w <= 0 || window_bounds.h <= 0) {
            return;
        }

        const WindowControlBarLayout layout = compute_window_control_bar_layout(window_bounds, style);
        if (layout.bar.w <= 0 || layout.bar.h <= 0) {
            return;
        }

        shader.draw_rect(screen_w, screen_h, layout.bar.x, layout.bar.y, layout.bar.w, layout.bar.h, style.bar_bg);
        shader.draw_rect(
            screen_w,
            screen_h,
            layout.bar.x,
            layout.bar.y + layout.bar.h - 1,
            layout.bar.w,
            1,
            style.border_color
        );

        auto draw_btn = [&](const nao::model::Rect& r, WindowControlAction action, const char* fallback_glyph) {
            const bool is_hovered = (hovered_action == action);
            const RgbaColor& bg = is_hovered
                ? (action == WindowControlAction::Close ? style.close_hover_bg : style.button_hover_bg)
                : style.button_bg;
            shader.draw_rect(screen_w, screen_h, r.x, r.y, r.w, r.h, bg);

            if (font_atlas != nullptr && font_atlas->valid()) {
                const float fh = static_cast<float>(font_atlas->pixel_height());
                const float gw = font_atlas->measure_text_width(fallback_glyph);
                const float gx = static_cast<float>(r.x) + (static_cast<float>(r.w) - gw) * 0.5f;
                const float gy = static_cast<float>(r.y) + (static_cast<float>(r.h) - fh) * 0.5f;
                font_atlas->draw_text(screen_w, screen_h, fallback_glyph, gx, gy, style.glyph_color);
            } else {
                const int cx = r.x + r.w / 2;
                const int cy = r.y + r.h / 2;
                shader.draw_rect(screen_w, screen_h, cx - 5, cy - 1, 10, 2, style.glyph_color);
            }
        };

        draw_btn(layout.minimize, WindowControlAction::Minimize, "-");
        draw_btn(
            layout.fullscreen,
            WindowControlAction::ToggleFullscreen,
            is_fullscreen ? "[]" : "[+]"
        );
        draw_btn(layout.close, WindowControlAction::Close, "x");
    }
} // namespace nao::shell