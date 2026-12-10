#pragma once

#include "compositor/widgets/settings.hpp"
#include "interface/i_settings_widget.hpp"

#include <functional>
#include <string>
#include <vector>

namespace nao::shell {
    class DropdownOption final : public IDropdownOption, public SettingsWidget {
    public:
        using ValueChangedCallback = IDropdownOption::ValueChangedCallback;

        DropdownOption(
            std::string key,
            std::string label,
            std::vector<std::string> options,
            int selected_index,
            nao::model::Rect bounds,
            ValueChangedCallback on_changed = {},
            std::shared_ptr<nao::render::FontAtlas> font_atlas = {}
        );

        int selected_index() const noexcept override { return selected_index_; }
        std::string selected_value() const override;
        bool is_open() const noexcept override { return open_; }
        bool is_dragging_scrollbar() const noexcept override { return dragging_scrollbar_; }
        bool is_capturing_pointer() const noexcept override { return dragging_scrollbar_; }

        void close() noexcept override {
            open_ = false;
            hovered_option_index_ = -1;
            dragging_scrollbar_ = false;
        }

        void set_selected_index(int index) noexcept override;
        void set_options(std::vector<std::string> options, int selected_index = 0) override;
        void set_max_visible_items(int count) noexcept override;

        bool contains_popup(double px, double py) const noexcept override;
        bool handle_pointer_move(double px, double py) noexcept override;
        bool handle_pointer_press(double px, double py) override;
        bool handle_pointer_wheel(double delta_y) noexcept override;
        void handle_pointer_release() noexcept override;

        void draw_base(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& rect_shader
        ) const override;

        void draw_popup(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& rect_shader
        ) const override;

        void draw(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& rect_shader
        ) const override;

    private:
        int item_height() const noexcept;
        int visible_item_count() const noexcept;
        int max_scroll_offset() const noexcept;
        void clamp_scroll() noexcept;
        nao::model::Rect popup_rect() const noexcept;
        nao::model::Rect scrollbar_track_rect() const noexcept;
        nao::model::Rect scrollbar_thumb_rect() const noexcept;
        void set_scroll_from_pointer_y(double py) noexcept;

        std::vector<std::string> options_;
        int selected_index_ = 0;
        ValueChangedCallback on_changed_;

        int max_visible_items_ = 5;
        int scroll_offset_ = 0;
        bool dragging_scrollbar_ = false;

        bool open_ = false;
        int hovered_option_index_ = -1;

        RgbaColor value_color_{0.48f, 0.76f, 1.00f, 1.00f};
        RgbaColor popup_bg_{0.08f, 0.11f, 0.16f, 0.98f};
        RgbaColor popup_hover_{0.19f, 0.27f, 0.40f, 0.98f};
        RgbaColor track_color_{0.11f, 0.15f, 0.21f, 0.95f};
        RgbaColor thumb_color_{0.38f, 0.56f, 0.80f, 0.95f};
        RgbaColor border_color_{0.30f, 0.42f, 0.60f, 0.95f};
    };
} // namespace nao::shell