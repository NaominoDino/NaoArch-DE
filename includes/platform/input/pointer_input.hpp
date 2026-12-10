#pragma once

#include "model/shell_layout.hpp"
#include "platform/input/input_events.hpp"

#include <libinput.h>
#include <vector>

namespace nao::platform {
    class PointerInput final {
    public:
        PointerInput(int screen_w, int screen_h);

        void set_screen_size(int screen_w, int screen_h) noexcept;
        void set_app_slots(std::vector<nao::model::AppSlot> slots);

        void set_on_pointer_event(PointerEventCallback cb);
        void set_on_slot_click(SlotClickCallback cb);

        void handle_pointer_motion(libinput_event_pointer* pev);
        void handle_pointer_motion_abs(libinput_event_pointer* pev);
        void handle_pointer_button(libinput_event_pointer* pev);
        void handle_pointer_scroll(libinput_event_pointer* pev);
        void handle_touch_down(libinput_event_touch* tev);
        void handle_touch_motion(libinput_event_touch* tev);
        void handle_touch_up(libinput_event_touch* tev);

        [[nodiscard]] double x() const noexcept { return x_; }
        [[nodiscard]] double y() const noexcept { return y_; }

    private:
        void clamp_position() noexcept;
        bool update_touch_position(libinput_event_touch* tev) noexcept;
        void emit_motion();
        void emit_press(double px, double py, MouseButton btn);
        void emit_release(double px, double py, MouseButton btn);
        void emit_click_at(double px, double py, MouseButton btn);

        int screen_w_ = 0;
        int screen_h_ = 0;
        double x_ = 0.0;
        double y_ = 0.0;

        bool left_button_down_ = false;
        double press_x_ = 0.0;
        double press_y_ = 0.0;

        std::vector<nao::model::AppSlot> app_slots_;
        PointerEventCallback on_pointer_event_;
        SlotClickCallback on_slot_click_;
    };
} // namespace nao::platform