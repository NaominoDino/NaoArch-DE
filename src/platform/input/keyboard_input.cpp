#include "platform/input/keyboard_input.hpp"

#include <linux/input-event-codes.h>
    namespace nao::platform {

    void KeyboardInput::set_on_key_event(KeyEventCallback cb) {
        on_key_event_ = std::move(cb);
    }

    void KeyboardInput::handle_keyboard_key(libinput_event_keyboard* kev) {
        if (!kev) {
            return;
        }

        const uint32_t keycode = libinput_event_keyboard_get_key(kev);
        const enum libinput_key_state key_state = libinput_event_keyboard_get_key_state(kev);
        const bool pressed = (key_state == LIBINPUT_KEY_STATE_PRESSED);

        update_modifier(keycode, pressed);

        if (!on_key_event_) {
            return;
        }

        KeyEvent ev;
        ev.state = pressed ? KeyEvent::State::Pressed : KeyEvent::State::Released;
        ev.keycode = keycode;
        ev.ctrl = ctrl_;
        ev.alt = alt_;
        ev.shift = shift_;

        on_key_event_(ev);
    }

    void KeyboardInput::update_modifier(uint32_t keycode, bool pressed) noexcept {
        switch (keycode) {
            case KEY_LEFTCTRL:
            case KEY_RIGHTCTRL:
                ctrl_ = pressed;
                break;
            case KEY_LEFTALT:
            case KEY_RIGHTALT:
                alt_ = pressed;
                break;
            case KEY_LEFTSHIFT:
            case KEY_RIGHTSHIFT:
                shift_ = pressed;
                break;
            default:
                break;
        }
    }
} // namespace nao::platform