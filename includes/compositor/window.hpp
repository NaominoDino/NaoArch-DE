#pragma once

#include "compositor/window_actions.hpp"
#include "compositor/window_control_bar.hpp"
#include "model/shell_layout.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"

#include <string>

namespace nao::shell {
    class Window {
    public:
        Window(std::string id, std::string title, nao::model::Rect bounds);
        virtual ~Window() = default;

        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;
        Window(Window&& other) noexcept;
        Window& operator=(Window&& other) noexcept;

        const std::string& id() const noexcept { return id_; }
        const std::string& title() const noexcept { return title_; }

        const WindowState& window_state() const noexcept { return state_; }
        WindowState& window_state() noexcept { return state_; }

        virtual void set_bounds(const nao::model::Rect& bounds) noexcept { state_.bounds = bounds; }
        const nao::model::Rect& bounds() const noexcept { return state_.bounds; }

        virtual void set_visible(bool visible) noexcept;
        bool visible() const noexcept { return state_.visible; }

        void set_focused(bool focused) noexcept { state_.focused = focused; }
        bool focused() const noexcept { return state_.focused; }

        bool minimized() const noexcept { return state_.minimized; }
        bool fullscreen() const noexcept { return state_.fullscreen; }
        int title_bar_height() const noexcept { return control_bar_style_.height; }
        const WindowControlBarStyle& control_bar_style() const noexcept { return control_bar_style_; }
        nao::model::Rect content_bounds() const noexcept;

        virtual void minimize() noexcept;
        void toggle_fullscreen(const nao::model::Rect& screen_bounds = {}) noexcept;
        virtual void close() noexcept;

        bool contains(double px, double py) const noexcept;

        virtual bool handle_pointer_move(double px, double py);
        virtual bool handle_pointer_press(double px, double py);
        virtual bool handle_pointer_wheel(double delta_y) noexcept {
            (void)delta_y;
            return false;
        }

        virtual void draw(int screen_w, int screen_h) const = 0;

    protected:
        WindowControlAction handle_control_bar_move(double px, double py) noexcept;
        bool handle_control_bar_press(double px, double py, const nao::model::Rect& screen_bounds = {}) noexcept;

        std::string id_;
        std::string title_;
        WindowState state_{};

        // References into state_ for backward compatibility with derived classes.
        nao::model::Rect& bounds_ = state_.bounds;
        bool& visible_ = state_.visible;
        bool& focused_ = state_.focused;

        WindowControlBarStyle control_bar_style_{};
        WindowControlAction hovered_control_action_ = WindowControlAction::None;

        RgbaColor panel_bg_{0.09f, 0.11f, 0.16f, 0.96f};
        RgbaColor border_color_{0.26f, 0.36f, 0.52f, 0.95f};
        int border_thickness_ = 2;
    };
} // namespace nao::shell