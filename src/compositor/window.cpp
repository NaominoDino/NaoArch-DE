#include "compositor/window.hpp"

#include <algorithm>

namespace nao::shell {
    Window::Window(std::string id, std::string title, nao::model::Rect bounds)
        : id_(std::move(id)), title_(std::move(title)), bounds_(bounds) {}

    void Window::set_visible(bool visible) noexcept {
        visible_ = visible;
        if (visible_) {
            minimized_ = false;
        } else {
            hovered_control_action_ = WindowControlAction::None;
        }
    }

    nao::model::Rect Window::content_bounds() const noexcept {
        const int bar_h = std::min(control_bar_style_.height, bounds_.h);
        return nao::model::Rect{
            bounds_.x,
            bounds_.y + bar_h,
            bounds_.w,
            std::max(0, bounds_.h - bar_h)
        };
    }

    void Window::minimize() noexcept {
        minimized_ = true;
        visible_ = false;
        focused_ = false;
        hovered_control_action_ = WindowControlAction::None;
    }

    void Window::toggle_fullscreen(const nao::model::Rect& screen_bounds) noexcept {
        if (!fullscreen_) {
            restore_bounds_ = bounds_;
            has_restore_bounds_ = true;
            if (screen_bounds.w > 0 && screen_bounds.h > 0) {
                bounds_ = screen_bounds;
            }
            fullscreen_ = true;
            minimized_ = false;
            visible_ = true;
        } else {
            if (has_restore_bounds_) {
                bounds_ = restore_bounds_;
            }
            fullscreen_ = false;
        }
    }

    void Window::close() noexcept {
        visible_ = false;
        minimized_ = false;
        fullscreen_ = false;
        focused_ = false;
        hovered_control_action_ = WindowControlAction::None;
    }

    bool Window::contains(double px, double py) const noexcept {
        if (!visible_) {
            return false;
        }
        return bounds_.contains(px, py);
    }

    WindowControlAction Window::handle_control_bar_move(double px, double py) noexcept {
        if (!visible_) {
            hovered_control_action_ = WindowControlAction::None;
            return WindowControlAction::None;
        }
        hovered_control_action_ = hit_test_window_control_bar(px, py, bounds_, control_bar_style_);
        return hovered_control_action_;
    }

    bool Window::handle_control_bar_press(double px, double py, const nao::model::Rect& screen_bounds) noexcept {
        if (!visible_) {
            return false;
        }
        const WindowControlAction action = hit_test_window_control_bar(px, py, bounds_, control_bar_style_);
        switch (action) {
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
        if (!visible_) {
            hovered_control_action_ = WindowControlAction::None;
            return false;
        }
        handle_control_bar_move(px, py);
        return contains(px, py);
    }

    bool Window::handle_pointer_press(double px, double py) {
        if (!visible_) {
            return false;
        }
        if (handle_control_bar_press(px, py)) {
            return true;
        }
        return contains(px, py);
    }
} // namespace nao::shell