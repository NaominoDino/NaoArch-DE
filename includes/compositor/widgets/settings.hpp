#pragma once

#include "compositor/views/settings_window_shader.hpp"
#include "interface/i_settings_widget.hpp"
#include "model/shell_layout.hpp"
#include "render/font_atlas.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"

#include <memory>
#include <string>

namespace nao::shell {
    class SettingsWidget : virtual public ISettingsWidget {
    public:
        using AnyChangedCallback = ISettingsWidget::AnyChangedCallback;

        SettingsWidget(
            std::string key,
            std::string label,
            nao::model::Rect bounds,
            std::shared_ptr<nao::render::FontAtlas> font_atlas
        );
        ~SettingsWidget() override = default;

        const std::string& key() const noexcept override { return key_; }
        const std::string& label() const noexcept override { return label_; }
        const nao::model::Rect& bounds() const noexcept override { return bounds_; }
        void set_bounds(nao::model::Rect bounds) noexcept override { bounds_ = bounds; }
        bool hovered() const noexcept { return hovered_; }

        void set_on_any_changed(AnyChangedCallback cb) override { on_any_changed_ = std::move(cb); }

        bool is_open() const noexcept override { return false; }
        void close() noexcept override {}
        bool contains_popup(double, double) const noexcept override { return false; }
        bool is_capturing_pointer() const noexcept override { return false; }

        bool handle_pointer_move(double px, double py) noexcept override = 0;
        bool handle_pointer_press(double px, double py) override = 0;
        bool handle_pointer_wheel(double) noexcept override { return false; }
        void handle_pointer_release() noexcept override {}

        void draw(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& rect_shader
        ) const override = 0;

    protected:
        void notify_any_changed() const {
            if (on_any_changed_) {
                on_any_changed_();
            }
        }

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
        AnyChangedCallback on_any_changed_;
        bool hovered_ = false;

        RgbaColor bg_color_{0.14f, 0.18f, 0.25f, 0.90f};
        RgbaColor hover_color_{0.20f, 0.27f, 0.38f, 0.95f};
        RgbaColor text_color_{0.92f, 0.95f, 0.98f, 1.00f};
    };
} // namespace nao::shell