#include "compositor/widgets/brightness_widget.hpp"

#include <GLES2/gl2.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>

namespace nao::shell {
    namespace {
        constexpr int kPopupWidth = 220;
        constexpr int kPopupHeight = 76;
        constexpr int kPopupMargin = 8;
        constexpr int kTrackHeight = 8;
        constexpr int kKnobWidth = 14;
        constexpr int kKnobHeight = 20;

        float clamp_alpha(float alpha) noexcept {
            return std::clamp(alpha, 0.0f, 1.0f);
        }

        void draw_rect_compat(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& shader,
            const nao::model::Rect& rect,
            float r,
            float g,
            float b,
            float a
        ) {
            if (rect.empty()) {
                return;
            }
            shader.draw_rect(
                screen_w,
                screen_h,
                rect.x,
                rect.y,
                rect.w,
                rect.h,
                RgbaColor{r, g, b, a}
            );
        }
    } // namespace

    nao::model::Rect BrightnessWidget::compute_pill_rect(
        const nao::model::Rect& top_bar,
        int right_edge_x,
        int pill_y,
        int pill_h,
        int width
    ) noexcept {
        const int w = std::max(24, std::min(width, top_bar.w));
        const int x = std::max(top_bar.x, right_edge_x - w);
        return nao::model::Rect{x, pill_y, w, std::max(4, pill_h)};
    }

    nao::model::BrightnessPopupLayout BrightnessWidget::compute_popup_layout(
        const nao::model::Rect& pill_rect,
        const nao::model::Rect& screen_bounds,
        int percent
    ) noexcept {
        const int clamped_pct = std::clamp(percent, 0, 100);
        const int max_w = std::max(120, screen_bounds.w - kPopupMargin * 2);
        const int panel_w = std::min(kPopupWidth, max_w);
        const int panel_h = kPopupHeight;

        const int min_x = screen_bounds.x + kPopupMargin;
        const int max_x = std::max(min_x, screen_bounds.x + screen_bounds.w - panel_w - kPopupMargin);
        const int centered_x = pill_rect.x + (pill_rect.w / 2) - (panel_w / 2);
        const int panel_x = std::clamp(centered_x, min_x, max_x);
        const int panel_y = pill_rect.y + pill_rect.h + kPopupMargin;

        nao::model::BrightnessPopupLayout layout{};
        layout.panel = nao::model::Rect{panel_x, panel_y, panel_w, panel_h};

        const int track_pad_x = 16;
        const int track_w = std::max(20, panel_w - track_pad_x * 2);
        const int track_y = panel_y + panel_h - 28;
        layout.track = nao::model::Rect{panel_x + track_pad_x, track_y, track_w, kTrackHeight};

        const int fill_w = static_cast<int>(
            std::lround((static_cast<double>(clamped_pct) / 100.0) * static_cast<double>(track_w))
        );
        layout.fill = nao::model::Rect{
            layout.track.x,
            layout.track.y,
            std::clamp(fill_w, 0, track_w),
            layout.track.h
        };

        const int knob_center_x = layout.track.x + layout.fill.w;
        const int knob_x = std::clamp(
            knob_center_x - (kKnobWidth / 2),
            layout.track.x - (kKnobWidth / 2),
            layout.track.x + layout.track.w - (kKnobWidth / 2)
        );
        const int knob_y = layout.track.y + (layout.track.h / 2) - (kKnobHeight / 2);
        layout.knob = nao::model::Rect{knob_x, knob_y, kKnobWidth, kKnobHeight};

        return layout;
    }

    bool BrightnessWidget::hit_test_pill(
        const nao::model::Rect& pill_rect,
        double px,
        double py
    ) noexcept {
        return pill_rect.contains(px, py);
    }

    bool BrightnessWidget::hit_test_popup(
        const nao::model::BrightnessPopupLayout& popup,
        double px,
        double py
    ) noexcept {
        return popup.panel.contains(px, py);
    }

    int BrightnessWidget::percent_from_track_x(
        const nao::model::Rect& track,
        double px
    ) noexcept {
        if (track.w <= 0) {
            return 0;
        }
        const double ratio = (px - static_cast<double>(track.x)) / static_cast<double>(track.w);
        const double clamped = std::clamp(ratio, 0.0, 1.0);
        return static_cast<int>(std::lround(clamped * 100.0));
    }

    void BrightnessWidget::draw_pill(
        int screen_w,
        int screen_h,
        const nao::model::Rect& pill_rect,
        const SettingsWindowShader& shader,
        const nao::model::BrightnessState& state,
        const nao::render::FontAtlas* font_atlas,
        float alpha_scale
    ) {
        if (pill_rect.empty() || !shader.valid()) {
            return;
        }

        const float a = clamp_alpha(alpha_scale);
        const float bg_r = state.popup_open ? 0.28f : (state.hovered ? 0.24f : 0.16f);
        const float bg_g = state.popup_open ? 0.36f : (state.hovered ? 0.30f : 0.21f);
        const float bg_b = state.popup_open ? 0.50f : (state.hovered ? 0.42f : 0.30f);

        draw_rect_compat(screen_w, screen_h, shader, pill_rect, bg_r, bg_g, bg_b, 0.92f * a);

        const std::string label = state.available
            ? ("BRI " + std::to_string(std::clamp(state.percent, 0, 100)) + "%")
            : "BRI N/A";

        if (font_atlas != nullptr && font_atlas->valid()) {
            const float fh = static_cast<float>(font_atlas->pixel_height());
            const float text_y = static_cast<float>(pill_rect.y) +
                                 (static_cast<float>(pill_rect.h) - fh) * 0.5f;
            const float text_x = static_cast<float>(pill_rect.x) + 8.0f;
            font_atlas->draw_text(
                screen_w,
                screen_h,
                label,
                text_x,
                text_y,
                RgbaColor{0.96f, 0.97f, 0.99f, a}
            );
        }
    }

    void BrightnessWidget::draw_popup(
        int screen_w,
        int screen_h,
        const nao::model::BrightnessPopupLayout& popup,
        const SettingsWindowShader& shader,
        const nao::model::BrightnessState& state,
        const nao::render::FontAtlas* font_atlas,
        float alpha_scale
    ) {
        if (popup.panel.empty()) {
            return;
        }
        if (!shader.valid()) {
            static bool logged = false;
            if (!logged) {
                logged = true;
                std::cerr << "[BrightnessWidget] shader invalid, skipping popup draw\n" << std::flush;
            }
            return;
        }

        const float a = clamp_alpha(alpha_scale);

        glDisable(GL_SCISSOR_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        draw_rect_compat(screen_w, screen_h, shader, popup.panel, 0.09f, 0.11f, 0.16f, 0.96f * a);
        draw_rect_compat(screen_w, screen_h, shader, popup.track, 0.22f, 0.26f, 0.34f, 0.95f * a);
        if (!popup.fill.empty()) {
            draw_rect_compat(screen_w, screen_h, shader, popup.fill, 0.95f, 0.74f, 0.24f, 0.98f * a);
        }
        draw_rect_compat(screen_w, screen_h, shader, popup.knob, 0.98f, 0.98f, 1.0f, 1.0f * a);

        if (font_atlas != nullptr && font_atlas->valid()) {
            const std::string title = state.available
                ? ("Brightness: " + std::to_string(std::clamp(state.percent, 0, 100)) + "%")
                : "Brightness: N/A";
            font_atlas->draw_text(
                screen_w,
                screen_h,
                title,
                static_cast<float>(popup.panel.x + 16),
                static_cast<float>(popup.panel.y + 14),
                RgbaColor{0.96f, 0.97f, 0.99f, a}
            );
        }
    }
} // namespace nao::shell