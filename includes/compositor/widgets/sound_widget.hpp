#pragma once

#include "compositor/views/settings_window_shader.hpp"
#include "model/shell_layout.hpp"
#include "model/sound/sound_popup_layout.hpp"
#include "render/font_atlas.hpp"

#include <string>

namespace nao::shell {
    class SoundWidget final {
    public:
        static nao::model::SoundPopupLayout compute_popup_layout(
            const nao::model::Rect& pill_rect,
            const nao::model::Rect& screen_bounds,
            const nao::model::SoundState& state
        );

        static bool hit_test_pill(const nao::model::Rect& pill_rect, double px, double py) noexcept;
        static bool hit_test_popup(const nao::model::SoundPopupLayout& layout, double px, double py) noexcept;
        static bool hit_test_mute_button(const nao::model::SoundPopupLayout& layout, double px, double py) noexcept;
        static std::string hit_test_device_row(const nao::model::SoundPopupLayout& layout, double px, double py);

        static int percent_from_track_x(const nao::model::Rect& track, double px) noexcept;

        static void draw_popup(
            int screen_w,
            int screen_h,
            const nao::model::SoundPopupLayout& layout,
            SettingsWindowShader& shader,
            const nao::model::SoundState& state,
            const nao::render::FontAtlas* font_atlas = nullptr,
            float alpha = 1.0f
        );
    };
} // namespace nao::shell