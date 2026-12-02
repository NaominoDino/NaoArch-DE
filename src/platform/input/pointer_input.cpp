#include "platform/input/pointer_input.hpp"

#include <algorithm>
#include <linux/input-event-codes.h>

namespace nao::platform {
    namespace {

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

    bool point_in_rect(double px, double py, const nao::model::Rect& r) noexcept {
        if (r.w <= 0 || r.h <= 0) {
            return false;
        }
        return px >= static_cast<double>(r.x) &&
            px < static_cast<double>(r.x + r.w) &&
            py >= static_cast<double>(r.y) &&
            py < static_cast<double>(r.y + r.h);
    }

    } // namespace

    PointerInput::PointerInput(int screen_w, int screen_h)
        : screen_w_(std::max(0, screen_w)),
        screen_h_(std::max(0, screen_h)),
        x_(screen_w_ > 0 ? static_cast<double>(screen_w_) * 0.5 : 0.0),
        y_(screen_h_ > 0 ? static_cast<double>(screen_h_) * 0.5 : 0.0) {}

    void PointerInput::set_screen_size(int screen_w, int screen_h) noexcept {
        screen_w_ = std::max(0, screen_w);
        screen_h_ = std::max(0, screen_h);

        const double max_x = screen_w_ > 0 ? static_cast<double>(screen_w_ - 1) : 0.0;
        const double max_y = screen_h_ > 0 ? static_cast<double>(screen_h_ - 1) : 0.0;
        x_ = std::clamp(x_, 0.0, max_x);
        y_ = std::clamp(y_, 0.0, max_y);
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

        const double dx = libinput_event_pointer_get_dx(pev);
        const double dy = libinput_event_pointer_get_dy(pev);

        const double max_x = screen_w_ > 0 ? static_cast<double>(screen_w_ - 1) : 0.0;
        const double max_y = screen_h_ > 0 ? static_cast<double>(screen_h_ - 1) : 0.0;
        x_ = std::clamp(x_ + dx, 0.0, max_x);
        y_ = std::clamp(y_ + dy, 0.0, max_y);

        emit_motion();
    }

    void PointerInput::handle_pointer_motion_abs(libinput_event_pointer* pev) {
        if (!pev || screen_w_ <= 0 || screen_h_ <= 0) {
            return;
        }

        const double ax = libinput_event_pointer_get_absolute_x_transformed(
            pev,
            static_cast<uint32_t>(screen_w_)
        );
        const double ay = libinput_event_pointer_get_absolute_y_transformed(
            pev,
            static_cast<uint32_t>(screen_h_)
        );

        x_ = std::clamp(ax, 0.0, static_cast<double>(screen_w_ - 1));
        y_ = std::clamp(ay, 0.0, static_cast<double>(screen_h_ - 1));

        emit_motion();
    }

    void PointerInput::handle_pointer_button(libinput_event_pointer* pev) {
        if (!pev) {
            return;
        }

        const MouseButton btn = to_mouse_button(libinput_event_pointer_get_button(pev));
        const enum libinput_button_state state = libinput_event_pointer_get_button_state(pev);

        PointerEvent ev;
        ev.x = x_;
        ev.y = y_;
        ev.button = btn;

        if (state == LIBINPUT_BUTTON_STATE_PRESSED) {
            ev.kind = PointerEvent::Kind::Press;
            if (on_pointer_event_) {
                on_pointer_event_(ev);
            }
        } else if (state == LIBINPUT_BUTTON_STATE_RELEASED) {
            ev.kind = PointerEvent::Kind::Release;
            if (on_pointer_event_) {
                on_pointer_event_(ev);
            }
            emit_click_at(x_, y_, btn);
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

        PointerEvent ev;
        ev.kind = PointerEvent::Kind::Scroll;
        ev.x = x_;
        ev.y = y_;
        ev.scroll_x = sx;
        ev.scroll_y = sy;

        if (on_pointer_event_) {
            on_pointer_event_(ev);
        }
    }

    void PointerInput::handle_touch_down(libinput_event_touch* tev) {
        if (!tev || screen_w_ <= 0 || screen_h_ <= 0) {
            return;
        }

        const double tx = libinput_event_touch_get_x_transformed(
            tev,
            static_cast<uint32_t>(screen_w_)
        );
        const double ty = libinput_event_touch_get_y_transformed(
            tev,
            static_cast<uint32_t>(screen_h_)
        );

        x_ = std::clamp(tx, 0.0, static_cast<double>(screen_w_ - 1));
        y_ = std::clamp(ty, 0.0, static_cast<double>(screen_h_ - 1));

        PointerEvent ev;
        ev.kind = PointerEvent::Kind::Press;
        ev.x = x_;
        ev.y = y_;
        ev.button = MouseButton::Left;

        if (on_pointer_event_) {
            on_pointer_event_(ev);
        }
    }

    void PointerInput::handle_touch_motion(libinput_event_touch* tev) {
        if (!tev || screen_w_ <= 0 || screen_h_ <= 0) {
            return;
        }

        const double tx = libinput_event_touch_get_x_transformed(
            tev,
            static_cast<uint32_t>(screen_w_)
        );
        const double ty = libinput_event_touch_get_y_transformed(
            tev,
            static_cast<uint32_t>(screen_h_)
        );

        x_ = std::clamp(tx, 0.0, static_cast<double>(screen_w_ - 1));
        y_ = std::clamp(ty, 0.0, static_cast<double>(screen_h_ - 1));

        emit_motion();
    }

    void PointerInput::handle_touch_up(libinput_event_touch* tev) {
        if (!tev) {
            return;
        }

        PointerEvent ev;
        ev.kind = PointerEvent::Kind::Release;
        ev.x = x_;
        ev.y = y_;
        ev.button = MouseButton::Left;

        if (on_pointer_event_) {
            on_pointer_event_(ev);
        }

        emit_click_at(x_, y_, MouseButton::Left);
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

    void PointerInput::emit_click_at(double px, double py, MouseButton btn) {
        if (btn != MouseButton::Left || !on_slot_click_) {
            return;
        }

        for (const auto& slot : app_slots_) {
            if (point_in_rect(px, py, slot.rect)) {
                on_slot_click_(slot);
                break;
            }
        }
    }
} // namespace nao::platform