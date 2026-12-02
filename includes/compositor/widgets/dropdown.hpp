#pragma once

#include "compositor/views/settings_window_shader.hpp"
#include "model/shell_layout.hpp"
#include "render/font_atlas.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nao::shell {
    class DropdownOption {
    public:
        using ValueChangedCallback = std::function<void(int index, const std::string& value)>;

        DropdownOption(
            std::string key,
            std::string label,
            std::vector<std::string> options,
            int selected_index,
            nao::model::Rect bounds,
            ValueChangedCallback on_changed = {},
            std::shared_ptr<nao::render::FontAtlas> font_atlas = {}
        );

        const std::string& key() const noexcept { return key_; }
        int selected_index() const noexcept { return selected_index_; }
        std::string selected_value() const;
        bool is_open() const noexcept { return open_; }
        bool is_dragging_scrollbar() const noexcept { return dragging_scrollbar_; }

        void close() noexcept {
            open_ = false;
            hovered_option_index_ = -1;
            dragging_scrollbar_ = false;
        }

        void set_bounds(nao::model::Rect bounds) noexcept { bounds_ = bounds; }
        void set_selected_index(int index) noexcept;
        void set_options(std::vector<std::string> options, int selected_index = 0);
        void set_max_visible_items(int count) noexcept;

        bool contains_popup(double px, double py) const noexcept;
        bool handle_pointer_move(double px, double py) noexcept;
        bool handle_pointer_press(double px, double py);
        bool handle_pointer_wheel(double delta_y) noexcept;
        void handle_pointer_release() noexcept;

        void draw_base(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& rect_shader
        ) const;

        void draw_popup(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& rect_shader
        ) const;

        void draw(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& rect_shader
        ) const;

    private:
        int item_height() const noexcept;
        int visible_item_count() const noexcept;
        int max_scroll_offset() const noexcept;
        void clamp_scroll() noexcept;
        nao::model::Rect popup_rect() const noexcept;
        nao::model::Rect scrollbar_track_rect() const noexcept;
        nao::model::Rect scrollbar_thumb_rect() const noexcept;
        void set_scroll_from_pointer_y(double py) noexcept;

        std::string key_;
        std::string label_;
        std::vector<std::string> options_;
        int selected_index_ = 0;
        nao::model::Rect bounds_{};
        ValueChangedCallback on_changed_;
        std::shared_ptr<nao::render::FontAtlas> font_atlas_;

        int max_visible_items_ = 5;
        int scroll_offset_ = 0;
        bool dragging_scrollbar_ = false;

        bool hovered_ = false;
        bool open_ = false;
        int hovered_option_index_ = -1;

        RgbaColor bg_color_{0.14f, 0.18f, 0.25f, 0.90f};
        RgbaColor hover_color_{0.20f, 0.27f, 0.38f, 0.95f};
        RgbaColor popup_bg_{0.08f, 0.11f, 0.16f, 0.98f};
        RgbaColor popup_hover_{0.19f, 0.27f, 0.40f, 0.98f};
        RgbaColor track_color_{0.11f, 0.15f, 0.21f, 0.95f};
        RgbaColor thumb_color_{0.38f, 0.56f, 0.80f, 0.95f};
        RgbaColor border_color_{0.30f, 0.42f, 0.60f, 0.95f};
        RgbaColor text_color_{0.92f, 0.95f, 0.98f, 1.00f};
        RgbaColor value_color_{0.48f, 0.76f, 1.00f, 1.00f};
    };
} // namespace nao::shell