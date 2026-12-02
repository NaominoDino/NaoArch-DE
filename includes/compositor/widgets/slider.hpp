#pragma once

#include "compositor/views/settings_window_shader.hpp"
#include "model/shell_layout.hpp"
#include "render/font_atlas.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"
#include <functional>
#include <memory>
#include <string>

namespace nao::shell {
    class SliderControl {
    public:
        using ValueChangedCallback = std::function<void(int value)>;

        SliderControl(
            std::string key,
            std::string label,
            int min_value,
            int max_value,
            int value,
            int step,
            std::string unit,
            nao::model::Rect bounds,
            ValueChangedCallback on_changed = {},
            std::shared_ptr<nao::render::FontAtlas> font_atlas = {}
        );

        const std::string& key() const noexcept { return key_; }
        int value() const noexcept { return value_; }
        bool dragging() const noexcept { return dragging_; }

        void set_bounds(nao::model::Rect bounds) noexcept { bounds_ = bounds; }
        void set_value(int value) noexcept;

        bool handle_pointer_move(double px, double py) noexcept;
        bool handle_pointer_press(double px, double py);
        void handle_pointer_release() noexcept { dragging_ = false; }

        void draw(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& rect_shader
        ) const;

    private:
        int value_from_x(double px) const noexcept;
        nao::model::Rect track_rect() const noexcept;

        std::string key_;
        std::string label_;
        int min_value_ = 0;
        int max_value_ = 100;
        int value_ = 0;
        int step_ = 1;
        std::string unit_;
        nao::model::Rect bounds_{};
        ValueChangedCallback on_changed_;
        std::shared_ptr<nao::render::FontAtlas> font_atlas_;

        bool hovered_ = false;
        bool dragging_ = false;

        RgbaColor bg_color_{0.14f, 0.18f, 0.25f, 0.90f};
        RgbaColor hover_color_{0.20f, 0.27f, 0.38f, 0.95f};
        RgbaColor track_bg_{0.08f, 0.11f, 0.16f, 0.95f};
        RgbaColor track_fill_{0.48f, 0.76f, 1.00f, 0.98f};
        RgbaColor thumb_color_{0.92f, 0.95f, 0.98f, 1.00f};
        RgbaColor text_color_{0.92f, 0.95f, 0.98f, 1.00f};
        RgbaColor value_color_{0.68f, 0.80f, 0.94f, 1.00f};
    };
} // namespace nao::shell