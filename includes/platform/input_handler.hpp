#pragma once

#include "model/shell_layout.hpp"
#include "platform/input/input_events.hpp"
#include "platform/input/keyboard_input.hpp"
#include "platform/input/pointer_input.hpp"

#include <libinput.h>
#include <libudev.h>
#include <string>
#include <vector>

namespace nao::platform {
    class InputHandler final {
    public:
        InputHandler(int screen_w, int screen_h, const std::string& seat = "seat0");
        ~InputHandler();

        InputHandler(const InputHandler&) = delete;
        InputHandler& operator=(const InputHandler&) = delete;
        InputHandler(InputHandler&&) = delete;
        InputHandler& operator=(InputHandler&&) = delete;

        void set_screen_size(int screen_w, int screen_h) noexcept;
        void set_app_slots(std::vector<nao::model::AppSlot> slots);

        void set_on_pointer_event(PointerEventCallback cb);
        void set_on_slot_click(SlotClickCallback cb);
        void set_on_key_event(KeyEventCallback cb);

        int fd() const noexcept;
        bool poll_and_dispatch(int timeout_ms = 0);

        PointerInput& pointer() noexcept { return pointer_; }
        const PointerInput& pointer() const noexcept { return pointer_; }

        KeyboardInput& keyboard() noexcept { return keyboard_; }
        const KeyboardInput& keyboard() const noexcept { return keyboard_; }

    private:
        static int open_restricted(const char* path, int flags, void* user_data);
        static void close_restricted(int fd, void* user_data);

        void init_libinput(const std::string& seat);
        void process_event(libinput_event* ev);
        void cleanup() noexcept;

        static constexpr libinput_interface kInterface_{
            &InputHandler::open_restricted,
            &InputHandler::close_restricted,
        };

        udev* udev_ = nullptr;
        libinput* li_ = nullptr;

        PointerInput pointer_;
        KeyboardInput keyboard_;
    };
} // namespace nao::platform