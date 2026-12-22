#include "platform/input/keyboard_input.hpp"

#include <linux/input-event-codes.h>
#include <utility>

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
        ev.codepoint = (pressed && !ctrl_ && !alt_)
            ? keycode_to_codepoint(keycode, shift_)
            : 0;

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

    uint32_t KeyboardInput::keycode_to_codepoint(uint32_t keycode, bool shift) noexcept {
        switch (keycode) {
            case KEY_SPACE: return ' ';
            case KEY_A: return shift ? 'A' : 'a';
            case KEY_B: return shift ? 'B' : 'b';
            case KEY_C: return shift ? 'C' : 'c';
            case KEY_D: return shift ? 'D' : 'd';
            case KEY_E: return shift ? 'E' : 'e';
            case KEY_F: return shift ? 'F' : 'f';
            case KEY_G: return shift ? 'G' : 'g';
            case KEY_H: return shift ? 'H' : 'h';
            case KEY_I: return shift ? 'I' : 'i';
            case KEY_J: return shift ? 'J' : 'j';
            case KEY_K: return shift ? 'K' : 'k';
            case KEY_L: return shift ? 'L' : 'l';
            case KEY_M: return shift ? 'M' : 'm';
            case KEY_N: return shift ? 'N' : 'n';
            case KEY_O: return shift ? 'O' : 'o';
            case KEY_P: return shift ? 'P' : 'p';
            case KEY_Q: return shift ? 'Q' : 'q';
            case KEY_R: return shift ? 'R' : 'r';
            case KEY_S: return shift ? 'S' : 's';
            case KEY_T: return shift ? 'T' : 't';
            case KEY_U: return shift ? 'U' : 'u';
            case KEY_V: return shift ? 'V' : 'v';
            case KEY_W: return shift ? 'W' : 'w';
            case KEY_X: return shift ? 'X' : 'x';
            case KEY_Y: return shift ? 'Y' : 'y';
            case KEY_Z: return shift ? 'Z' : 'z';
            case KEY_1: return shift ? '!' : '1';
            case KEY_2: return shift ? '@' : '2';
            case KEY_3: return shift ? '#' : '3';
            case KEY_4: return shift ? '$' : '4';
            case KEY_5: return shift ? '%' : '5';
            case KEY_6: return shift ? '^' : '6';
            case KEY_7: return shift ? '&' : '7';
            case KEY_8: return shift ? '*' : '8';
            case KEY_9: return shift ? '(' : '9';
            case KEY_0: return shift ? ')' : '0';
            case KEY_MINUS: return shift ? '_' : '-';
            case KEY_EQUAL: return shift ? '+' : '=';
            case KEY_LEFTBRACE: return shift ? '{' : '[';
            case KEY_RIGHTBRACE: return shift ? '}' : ']';
            case KEY_BACKSLASH: return shift ? '|' : '\\';
            case KEY_SEMICOLON: return shift ? ':' : ';';
            case KEY_APOSTROPHE: return shift ? '"' : '\'';
            case KEY_GRAVE: return shift ? '~' : '`';
            case KEY_COMMA: return shift ? '<' : ',';
            case KEY_DOT: return shift ? '>' : '.';
            case KEY_SLASH: return shift ? '?' : '/';
            case KEY_TAB: return '\t';
            default: return 0;
        }
    }

} // namespace nao::platform