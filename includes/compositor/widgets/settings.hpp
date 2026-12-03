#pragma once

#include "compositor/views/settings_window_shader.hpp"
#include "model/shell_layout.hpp"
#include "render/font_atlas.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"

#include <memory>
#include <string>

namespace nao::shell {
    class SettingsWidget {
    public:
        SettingsWidget(
            std::string key,
            std::string label,
            nao::model::Rect bounds,
            std::shared_ptr<nao::render::FontAtlas> font_atlas = {}
        );
        virtual ~SettingsWidget() = default;

        SettingsWidget(const SettingsWidget&) = default;
        SettingsWidget& operator=(const SettingsWidget&) = default;
        SettingsWidget(SettingsWidget&&) = default;
        SettingsWidget& operator=(SettingsWidget&&) = default;

        const std::string& key() const noexcept { return key_; }
        const std::string& label() const noexcept { return label_; }
        const nao::model::Rect& bounds() const noexcept { return bounds_; }

        virtual void set_bounds(nao::model::Rect bounds) noexcept { bounds_ = bounds; }
        void set_font_atlas(std::shared_ptr<nao::render::FontAtlas> font_atlas) noexcept {
            font_atlas_ = std::move(font_atlas);
        }

        bool is_hovered() const noexcept { return hovered_; }
        virtual bool is_capturing_pointer() const noexcept { return false; }
        virtual bool contains_popup(double, double) const noexcept { return false; }
        virtual bool is_open() const noexcept { return false; }
        virtual void close() noexcept {}

        virtual bool handle_pointer_move(double px, double py) noexcept = 0;
        virtual bool handle_pointer_press(double px, double py) = 0;
        virtual bool handle_pointer_wheel(double) noexcept { return false; }
        virtual void handle_pointer_release() noexcept {}

        virtual void draw(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& rect_shader
        ) const = 0;

    protected:
        void draw_row_container(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& rect_shader,
            bool highlighted
        ) const;

        void draw_label_text(
            int screen_w,
            int screen_h,
            float right_limit_x = 0.0f
        ) const;

        std::string key_;
        std::string label_;
        nao::model::Rect bounds_{};
        std::shared_ptr<nao::render::FontAtlas> font_atlas_;
        bool hovered_ = false;

        RgbaColor bg_color_{0.14f, 0.18f, 0.25f, 0.90f};
        RgbaColor hover_color_{0.20f, 0.27f, 0.38f, 0.95f};
        RgbaColor text_color_{0.92f, 0.95f, 0.98f, 1.00f};
        RgbaColor value_color_{0.48f, 0.76f, 1.00f, 1.00f};
    };
} // namespace nao::shell