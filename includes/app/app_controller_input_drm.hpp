#pragma once

#include "compositor/widgets/taskbar_context_menu.hpp"
#include "compositor/window_controller.hpp"
#include "model/shell_layout.hpp"
#include "platform/input_handler.hpp"
#include "shell/bottom_bar/bottom_bar.hpp"
#include "shell/shortcuts_config.hpp"

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nao::app {
    struct DrmInputContext {
        int screen_w = 0;
        int screen_h = 0;
        std::unique_ptr<nao::platform::InputHandler>* drm_input = nullptr;
        const std::vector<nao::model::AppSlot>* app_slots = nullptr;
        nao::shell::BottomBar* bottom_bar = nullptr;
        nao::shell::WindowController* window_controller = nullptr;
        nao::shell::TaskbarContextMenu* context_menu = nullptr;
        const nao::shell::ShortcutsConfig* shortcuts_cfg = nullptr;

        double* pointer_x = nullptr;
        double* pointer_y = nullptr;
        bool* left_alt_down = nullptr;
        bool* right_alt_down = nullptr;
        std::atomic<bool>* running = nullptr;
        std::atomic<bool>* needs_redraw = nullptr;

        std::function<bool(double, double)> handle_brightness_move;
        std::function<bool(double, double)> handle_brightness_press;
        std::function<bool()> handle_brightness_release;
        std::function<bool(double, double, double)> handle_brightness_wheel;

        std::function<bool(double, double)> handle_sound_move;
        std::function<bool(double, double)> handle_sound_press;
        std::function<bool()> handle_sound_release;
        std::function<bool(double, double, double)> handle_sound_wheel;

        std::function<void(const nao::model::AppSlot&, double, double)> handle_slot_click;
        std::function<void(const nao::model::AppSlot&)> open_context_menu;
        std::function<void()> rebuild_taskbar_layout;
    };

    void wire_drm_input(DrmInputContext& ctx);
} // namespace nao::app