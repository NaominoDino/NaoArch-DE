#include "platform/input/pointer_input.hpp"

#include <algorithm>
#include <linux/input-event-codes.h>

namespace nao::platform {
    namespace {

    constexpr double kClickSlopPx = 6.0;

    MouseButton to_mouse_button(uint32_t button_code) noexcept {
        switch (button_code) {
            case BTN_LEFT:
                return MouseButton::Left;
            case BTN_RIGHT:
                return MouseButton::Right;
            case BTN_MIDDLE:
                return MouseButton::Middle;
            default:
                return MouseButton::Other;
        }
    }

    } // namespace

    PointerInput::PointerInput(int screen_w, int screen_h)
        : screen_w_(std::max(0, screen_w)),
          screen_h_(std::max(0, screen_h)),
          x_(screen_w_ > 0 ? static_cast<double>(screen_w_) * 0.5 : 0.0),
          y_(screen_h_ > 0 ? static_cast<double>(screen_h_) * 0.5 : 0.0) {}

    void PointerInput::clamp_position() noexcept {
        const double max_x = screen_w_ > 0 ? static_cast<double>(screen_w_ - 1) : 0.0;
        const double max_y = screen_h_ > 0 ? static_cast<double>(screen_h_ - 1) : 0.0;
        x_ = std::clamp(x_, 0.0, max_x);
        y_ = std::clamp(y_, 0.0, max_y);
    }

    void PointerInput::set_screen_size(int screen_w, int screen_h) noexcept {
        screen_w_ = std::max(0, screen_w);
        screen_h_ = std::max(0, screen_h);
        clamp_position();
    }

    void PointerInput::set_app_slots(std::vector<nao::model::AppSlot> slots) {
        app_slots_ = std::move(slots);
    }

    void PointerInput::set_on_pointer_event(PointerEventCallback cb) {
        on_pointer_event_ = std::move(cb);
    }

    void PointerInput::set_on_slot_click(SlotClickCallback cb) {
        on_slot_click_ = std::move(cb);
    }

    void PointerInput::handle_pointer_motion(libinput_event_pointer* pev) {
        if (!pev) {
            return;
        }

        x_ += libinput_event_pointer_get_dx(pev);
        y_ += libinput_event_pointer_get_dy(pev);
        clamp_position();
        emit_motion();
    }

    void PointerInput::handle_pointer_motion_abs(libinput_event_pointer* pev) {
        if (!pev || screen_w_ <= 0 || screen_h_ <= 0) {
            return;
        }

        x_ = libinput_event_pointer_get_absolute_x_transformed(
            pev,
            static_cast<uint32_t>(screen_w_)
        );
        y_ = libinput_event_pointer_get_absolute_y_transformed(
            pev,
            static_cast<uint32_t>(screen_h_)
        );
        clamp_position();
        emit_motion();
    }

    void PointerInput::handle_pointer_button(libinput_event_pointer* pev) {
        if (!pev) {
            return;
        }

        const MouseButton btn = to_mouse_button(libinput_event_pointer_get_button(pev));
        const enum libinput_button_state state = libinput_event_pointer_get_button_state(pev);

        if (state == LIBINPUT_BUTTON_STATE_PRESSED) {
            emit_press(x_, y_, btn);
        } else if (state == LIBINPUT_BUTTON_STATE_RELEASED) {
            emit_release(x_, y_, btn);
        }
    }

    void PointerInput::handle_pointer_scroll(libinput_event_pointer* pev) {
        if (!pev) {
            return;
        }

        double sx = 0.0;
        double sy = 0.0;

        if (libinput_event_pointer_has_axis(pev, LIBINPUT_POINTER_AXIS_SCROLL_HORIZONTAL)) {
            sx = libinput_event_pointer_get_scroll_value(pev, LIBINPUT_POINTER_AXIS_SCROLL_HORIZONTAL);
        }
        if (libinput_event_pointer_has_axis(pev, LIBINPUT_POINTER_AXIS_SCROLL_VERTICAL)) {
            sy = libinput_event_pointer_get_scroll_value(pev, LIBINPUT_POINTER_AXIS_SCROLL_VERTICAL);
        }

        if (!on_pointer_event_) {
            return;
        }

        PointerEvent ev;
        ev.kind = PointerEvent::Kind::Scroll;
        ev.x = x_;
        ev.y = y_;
        ev.scroll_x = sx;
        ev.scroll_y = sy;
        on_pointer_event_(ev);
    }

    bool PointerInput::update_touch_position(libinput_event_touch* tev) noexcept {
        if (!tev || screen_w_ <= 0 || screen_h_ <= 0) {
            return false;
        }

        x_ = libinput_event_touch_get_x_transformed(tev, static_cast<uint32_t>(screen_w_));
        y_ = libinput_event_touch_get_y_transformed(tev, static_cast<uint32_t>(screen_h_));
        clamp_position();
        return true;
    }

    void PointerInput::handle_touch_down(libinput_event_touch* tev) {
        if (update_touch_position(tev)) {
            emit_press(x_, y_, MouseButton::Left);
        }
    }

    void PointerInput::handle_touch_motion(libinput_event_touch* tev) {
        if (update_touch_position(tev)) {
            emit_motion();
        }
    }

    void PointerInput::handle_touch_up(libinput_event_touch* tev) {
        if (!tev) {
            return;
        }
        emit_release(x_, y_, MouseButton::Left);
    }

    void PointerInput::emit_motion() {
        if (!on_pointer_event_) {
            return;
        }

        PointerEvent ev;
        ev.kind = PointerEvent::Kind::Move;
        ev.x = x_;
        ev.y = y_;
        on_pointer_event_(ev);
    }

    void PointerInput::emit_press(double px, double py, MouseButton btn) {
        if (btn == MouseButton::Left) {
            left_button_down_ = true;
            press_x_ = px;
            press_y_ = py;
        }

        if (!on_pointer_event_) {
            return;
        }

        PointerEvent ev;
        ev.kind = PointerEvent::Kind::Press;
        ev.x = px;
        ev.y = py;
        ev.button = btn;
        on_pointer_event_(ev);
    }

    void PointerInput::emit_release(double px, double py, MouseButton btn) {
        const bool was_left_down = (btn == MouseButton::Left) && left_button_down_;
        const double dx = px - press_x_;
        const double dy = py - press_y_;
        const bool within_click_slop = (dx * dx + dy * dy) <= (kClickSlopPx * kClickSlopPx);

        if (btn == MouseButton::Left) {
            left_button_down_ = false;
        }

        if (on_pointer_event_) {
            PointerEvent ev;
            ev.kind = PointerEvent::Kind::Release;
            ev.x = px;
            ev.y = py;
            ev.button = btn;
            on_pointer_event_(ev);
        }

        if (was_left_down && within_click_slop) {
            emit_click_at(px, py, btn);
        }
    }

    void PointerInput::emit_click_at(double px, double py, MouseButton btn) {
        if (btn != MouseButton::Left || !on_slot_click_) {
            return;
        }

        for (const auto& slot : app_slots_) {
            if (!slot.rect.empty() && slot.rect.contains(px, py)) {
                on_slot_click_(slot);
                break;
            }
        }
    }
} // namespace nao::platform