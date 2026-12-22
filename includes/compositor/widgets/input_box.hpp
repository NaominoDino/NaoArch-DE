// includes/compositor/widgets/input_box.hpp
#pragma once

#include "compositor/views/settings_window_shader.hpp"
#include "model/shell_layout.hpp"
#include "render/font_atlas.hpp"

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>

namespace nao::shell {
    class InputBox {
    public:
        InputBox() = default;
        InputBox(std::string id, nao::model::Rect bounds, std::string value = {});

        const std::string& id() const noexcept { return id_; }

        void set_bounds(const nao::model::Rect& bounds) noexcept { bounds_ = bounds; }
        const nao::model::Rect& bounds() const noexcept { return bounds_; }

        void set_value(std::string value);
        const std::string& value() const noexcept { return value_; }

        void set_prefix(std::string prefix) { prefix_ = std::move(prefix); }
        const std::string& prefix() const noexcept { return prefix_; }

        void set_placeholder(std::string placeholder) { placeholder_ = std::move(placeholder); }

        bool focused() const noexcept { return focused_; }
        void set_focused(bool focused) noexcept;

        void set_on_change(std::function<void(const std::string&)> cb) { on_change_ = std::move(cb); }
        void set_on_submit(std::function<void(const std::string&)> cb) { on_submit_ = std::move(cb); }

        bool contains(double px, double py) const noexcept;
        bool handle_pointer_move(double px, double py) noexcept;
        bool handle_pointer_press(double px, double py) noexcept;

        // Feed printable UTF-8/ASCII codepoints from X11/DRM input layer.
        bool handle_char(uint32_t codepoint);
        bool handle_backspace();
        bool handle_delete();
        bool handle_move_cursor(int delta) noexcept;
        bool handle_submit();

        void draw(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& shader,
            const nao::render::FontAtlas* font_atlas
        ) const;

    private:
        void notify_changed();

        std::string id_;
        nao::model::Rect bounds_{};
        std::string value_;
        std::string prefix_;
        std::string placeholder_;
        std::size_t cursor_pos_ = 0;
        bool focused_ = false;
        bool hovered_ = false;
        std::function<void(const std::string&)> on_change_;
        std::function<void(const std::string&)> on_submit_;
    };
} // namespace nao::shell