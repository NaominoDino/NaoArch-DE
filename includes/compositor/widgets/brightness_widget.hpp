#pragma once

#include "compositor/views/settings_window_shader.hpp"
#include "model/brightness/brightness_popup_layout.hpp"
#include "model/brightness/brightness_state.hpp"
#include "model/shell_layout.hpp"
#include "render/font_atlas.hpp"

namespace nao::shell {
    class BrightnessWidget final {
    public:
        static constexpr int kDefaultPillWidth = 84;

        [[nodiscard]] static nao::model::Rect compute_pill_rect(
            const nao::model::Rect& top_bar,
            int right_edge_x,
            int pill_y,
            int pill_h,
            int width = kDefaultPillWidth
        ) noexcept;

        [[nodiscard]] static nao::model::BrightnessPopupLayout compute_popup_layout(
            const nao::model::Rect& pill_rect,
            const nao::model::Rect& screen_bounds,
            int percent
        ) noexcept;

        [[nodiscard]] static bool hit_test_pill(
            const nao::model::Rect& pill_rect,
            double px,
            double py
        ) noexcept;

        [[nodiscard]] static bool hit_test_popup(
            const nao::model::BrightnessPopupLayout& popup,
            double px,
            double py
        ) noexcept;

        [[nodiscard]] static int percent_from_track_x(
            const nao::model::Rect& track,
            double px
        ) noexcept;

        static void draw_pill(
            int screen_w,
            int screen_h,
            const nao::model::Rect& pill_rect,
            const SettingsWindowShader& shader,
            const nao::model::BrightnessState& state,
            const nao::render::FontAtlas* font_atlas,
            float alpha_scale = 1.0f
        );

        static void draw_popup(
            int screen_w,
            int screen_h,
            const nao::model::BrightnessPopupLayout& popup,
            const SettingsWindowShader& shader,
            const nao::model::BrightnessState& state,
            const nao::render::FontAtlas* font_atlas,
            float alpha_scale = 1.0f
        );
    };
} // namespace nao::shell