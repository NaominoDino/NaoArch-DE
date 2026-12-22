#pragma once

#include "model/shell_layout.hpp"

#include <cstdint>
#include <functional>

namespace nao::platform {
    enum class MouseButton {
        Left,
        Right,
        Middle,
        Other
    };

    struct PointerEvent {
        enum class Kind {
            Move,
            Press,
            Release,
            Scroll
        };

        Kind kind = Kind::Move;
        double x = 0.0;
        double y = 0.0;
        double scroll_x = 0.0;
        double scroll_y = 0.0;
        MouseButton button = MouseButton::Left;
    };

    struct KeyEvent {
        enum class State {
            Pressed,
            Released
        };

        State state = State::Pressed;
        uint32_t keycode = 0;   // Linux evdev KEY_* code (e.g., KEY_ESC, KEY_ENTER)
        uint32_t codepoint = 0; // Printable ASCII codepoint when pressed (0 if non-text)
        bool ctrl = false;
        bool alt = false;
        bool shift = false;
    };

    using SlotClickCallback = std::function<void(const nao::model::AppSlot& slot)>;
    using PointerEventCallback = std::function<void(const PointerEvent& ev)>;
    using KeyEventCallback = std::function<void(const KeyEvent& ev)>;
} // namespace nao::platform