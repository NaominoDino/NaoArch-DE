#pragma once

#include "app/process_lifecycle.hpp"
#include "compositor/views/settings_window.hpp"
#include "compositor/window_controller.hpp"
#include "interface/i_display.hpp"
#include "model/shell_layout.hpp"
#include "platform/battery_info.hpp"
#include "platform/input_handler.hpp"
#include "platform/power.hpp"
#include "render/cursor_renderer.hpp"
#include "shell/bottom_bar/bottom_bar.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"
#include "shell/top_bar.hpp"
#include "shell/top_bar/brightness_controller.hpp"

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <string>

namespace nao::app {
    struct DisplayModuleContext {
        RuntimeFlags* flags = nullptr;
        bool use_x11 = false;
        nao::shell::RenderTargetBackend active_target = nao::shell::RenderTargetBackend::X11;

        std::unique_ptr<nao::interface::IDisplay>* display = nullptr;
        nao::platform::SysfsPowerProvider* power = nullptr;
        nao::shell::TopBarConfig* top_bar_cfg = nullptr;
        nao::shell::BottomBarConfig* bar_cfg = nullptr;
        nao::model::BarMetricsConfig* metrics = nullptr;

        int* screen_w = nullptr;
        int* screen_h = nullptr;
        std::string* clock = nullptr;
        nao::platform::BatteryInfo* bat = nullptr;

        nao::shell::TopBar* top_bar = nullptr;
        nao::shell::BottomBar* bottom_bar = nullptr;
        nao::render::CursorRenderer* cursor = nullptr;
        std::unique_ptr<nao::platform::InputHandler>* drm_input = nullptr;
        nao::shell::WindowController* window_controller = nullptr;
        nao::shell::BrightnessController* brightness_controller = nullptr;
        nao::model::Rect* settings_bounds = nullptr;
        std::atomic<bool>* needs_redraw = nullptr;

        std::function<void()> rebuild_taskbar_layout;
        std::function<void()> sync_brightness_popup_layout;
        std::function<void()> poll_external_watcher;
        std::function<void()> render_frame;
    };

    std::unique_ptr<nao::interface::IDisplay> create_display_backend(
        bool use_x11,
        uint32_t init_w,
        uint32_t init_h,
        uint32_t init_hz,
        const char* env_display
    );

    nao::shell::DisplaySettingsState seed_display_flags_and_state(
        nao::interface::IDisplay& display,
        RuntimeFlags& flags,
        nao::shell::RenderTargetBackend active_target
    );

    void apply_screen_metrics(DisplayModuleContext& ctx, bool rebuild_settings);

    void poll_status_tick(
        DisplayModuleContext& ctx,
        std::chrono::steady_clock::time_point& last_status_poll
    );
} // namespace nao::app