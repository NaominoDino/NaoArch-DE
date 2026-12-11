#include "compositor/window.hpp"

#include <algorithm>
#include <utility>

namespace nao::shell {
    Window::Window(std::string id, std::string title, nao::model::Rect bounds)
        : id_(std::move(id)), title_(std::move(title)) {
        state_.bounds = bounds;
    }

    Window::Window(Window&& other) noexcept
        : id_(std::move(other.id_)),
          title_(std::move(other.title_)),
          state_(other.state_),
          control_bar_style_(other.control_bar_style_),
          hovered_control_action_(other.hovered_control_action_),
          panel_bg_(other.panel_bg_),
          border_color_(other.border_color_),
          border_thickness_(other.border_thickness_) {
        other.state_ = {};
        other.hovered_control_action_ = WindowControlAction::None;
    }

    Window& Window::operator=(Window&& other) noexcept {
        if (this != &other) {
            id_ = std::move(other.id_);
            title_ = std::move(other.title_);
            state_ = other.state_;
            control_bar_style_ = other.control_bar_style_;
            hovered_control_action_ = other.hovered_control_action_;
            panel_bg_ = other.panel_bg_;
            border_color_ = other.border_color_;
            border_thickness_ = other.border_thickness_;

            other.state_ = {};
            other.hovered_control_action_ = WindowControlAction::None;
        }
        return *this;
    }

    void Window::set_visible(bool visible) noexcept {
        state_.visible = visible;
        if (state_.visible) {
            state_.minimized = false;
        } else {
            hovered_control_action_ = WindowControlAction::None;
        }
    }

    nao::model::Rect Window::content_bounds() const noexcept {
        const int bar_h = std::min(control_bar_style_.height, state_.bounds.h);
        return nao::model::Rect{
            state_.bounds.x,
            state_.bounds.y + bar_h,
            state_.bounds.w,
            std::max(0, state_.bounds.h - bar_h)
        };
    }

    void Window::minimize() noexcept {
        apply_window_minimize(state_);
        hovered_control_action_ = WindowControlAction::None;
    }

    void Window::toggle_fullscreen(const nao::model::Rect& screen_bounds) noexcept {
        apply_window_toggle_fullscreen(state_, screen_bounds);
    }

    void Window::close() noexcept {
        apply_window_exit(state_);
        hovered_control_action_ = WindowControlAction::None;
    }

    bool Window::contains(double px, double py) const noexcept {
        if (!state_.visible) {
            return false;
        }
        return state_.bounds.contains(px, py);
    }

    WindowControlAction Window::handle_control_bar_move(double px, double py) noexcept {
        if (!state_.visible) {
            hovered_control_action_ = WindowControlAction::None;
            return WindowControlAction::None;
        }
        hovered_control_action_ = hit_test_window_control_bar(px, py, state_.bounds, control_bar_style_);
        return hovered_control_action_;
    }

    bool Window::handle_control_bar_press(double px, double py, const nao::model::Rect& screen_bounds) noexcept {
        if (!state_.visible) {
            return false;
        }
        switch (hit_test_window_control_bar(px, py, state_.bounds, control_bar_style_)) {
            case WindowControlAction::Minimize:
                minimize();
                return true;
            case WindowControlAction::ToggleFullscreen:
                toggle_fullscreen(screen_bounds);
                return true;
            case WindowControlAction::Close:
                close();
                return true;
            case WindowControlAction::DragTitleBar:
                return true;
            case WindowControlAction::None:
                return false;
        }
        return false;
    }

    bool Window::handle_pointer_move(double px, double py) {
        if (!state_.visible) {
            hovered_control_action_ = WindowControlAction::None;
            return false;
        }
        handle_control_bar_move(px, py);
        return contains(px, py);
    }

    bool Window::handle_pointer_press(double px, double py) {
        if (!state_.visible) {
            return false;
        }
        if (handle_control_bar_press(px, py)) {
            return true;
        }
        return contains(px, py);
    }
} // namespace nao::shell