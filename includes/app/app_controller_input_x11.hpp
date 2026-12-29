#pragma once

#include "app/process_lifecycle.hpp"
#include "compositor/window_controller.hpp"
#include "interface/i_display.hpp"
#include "model/shell_layout.hpp"
#include "platform/x11_event_poller.hpp"
#include "render/font_atlas.hpp"
#include "shell/bottom_bar/bottom_bar.hpp"
#include "shell/shortcuts_config.hpp"

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nao::app {
    struct X11InputContext {
        bool use_x11 = false;
        nao::interface::IDisplay* display = nullptr;
        std::unique_ptr<nao::platform::X11EventPoller>* x11_poller = nullptr;
        int* screen_w = nullptr;
        int* screen_h = nullptr;
        std::shared_ptr<nao::render::FontAtlas> font_atlas;

        nao::shell::WindowController* window_controller = nullptr;
        nao::shell::BottomBar* bottom_bar = nullptr;
        const std::vector<nao::model::AppSlot>* app_slots = nullptr;
        const nao::shell::ShortcutsConfig* shortcuts_cfg = nullptr;

        double* pointer_x = nullptr;
        double* pointer_y = nullptr;
        RuntimeFlags* flags = nullptr;
        std::atomic<bool>* needs_redraw = nullptr;

        std::function<void(const nao::model::AppSlot&, double, double)> handle_slot_click;
        std::function<void(const std::string&)> launch_app_command;
        std::function<void()> rebuild_taskbar_layout;
        std::function<void(bool)> apply_screen_metrics;

        std::function<bool(double, double)> handle_brightness_move;
        std::function<bool(double, double)> handle_brightness_press;
        std::function<bool()> handle_brightness_release;
        std::function<bool(double, double, double)> handle_brightness_wheel;

        std::function<bool(double, double)> handle_sound_move;
        std::function<bool(double, double)> handle_sound_press;
        std::function<bool()> handle_sound_release;
        std::function<bool(double, double, double)> handle_sound_wheel;
    };

    void init_x11_poller(X11InputContext& ctx);
    void wire_x11_focus_callback(X11InputContext& ctx);
    void poll_x11_events_once(X11InputContext& ctx);
} // namespace nao::app