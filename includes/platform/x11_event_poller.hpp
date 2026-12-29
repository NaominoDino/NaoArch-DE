#pragma once

#include "compositor/window_controller.hpp"
#include "model/shell_layout.hpp"
#include "platform/input/input_events.hpp"
#include "platform/x11_display.hpp"
#include "render/font_atlas.hpp"
#include "shell/bottom_bar/bottom_bar.hpp"

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nao::platform {
    struct X11PollerCallbacks {
        std::function<void(const nao::model::AppSlot&)> on_slot_click;
        std::function<void(const std::string& cmd)> on_launch_command;
        std::function<void()> on_escape;
        std::function<bool(uint32_t keysym, bool alt_pressed)> on_key_press;
        KeyEventCallback on_key_event;

        std::function<bool(double x, double y)> on_pointer_move;
        std::function<bool(double x, double y)> on_pointer_press;
        std::function<bool()> on_pointer_release;
        std::function<bool(double delta_y, double x, double y)> on_pointer_wheel;
    };

    class X11EventPoller {
    public:
        X11EventPoller(
            X11Display& display,
            int& screen_w,
            int& screen_h,
            std::shared_ptr<nao::render::FontAtlas> font_atlas = nullptr
        ) noexcept;
        ~X11EventPoller() noexcept;

        X11EventPoller(const X11EventPoller&) = delete;
        X11EventPoller& operator=(const X11EventPoller&) = delete;

        void poll_events(
            nao::shell::WindowController& window_controller,
            nao::shell::BottomBar& bottom_bar,
            const std::vector<nao::model::AppSlot>& app_slots,
            double& pointer_x,
            double& pointer_y,
            std::atomic<bool>& needs_redraw,
            std::atomic<bool>& running,
            const X11PollerCallbacks& callbacks = {}
        );

    private:
        X11Display& display_;
        int& screen_w_;
        int& screen_h_;
        std::shared_ptr<nao::render::FontAtlas> font_atlas_;
    };
} // namespace nao::platform