#pragma once

#include "platform/input/input_events.hpp"

#include <cstdint>
#include <libinput.h>

namespace nao::platform {
    class KeyboardInput final {
    public:
        void set_on_key_event(KeyEventCallback cb);
        void handle_keyboard_key(libinput_event_keyboard* kev);

        bool ctrl() const noexcept { return ctrl_; }
        bool alt() const noexcept { return alt_; }
        bool shift() const noexcept { return shift_; }

    private:
        void update_modifier(uint32_t keycode, bool pressed) noexcept;
        static uint32_t keycode_to_codepoint(uint32_t keycode, bool shift) noexcept;

        bool ctrl_ = false;
        bool alt_ = false;
        bool shift_ = false;
        KeyEventCallback on_key_event_;
    };
} // namespace nao::platform