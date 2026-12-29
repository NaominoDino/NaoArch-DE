#pragma once

#include "app/process_lifecycle.hpp"
#include "compositor/views/settings_window.hpp"
#include "compositor/window_controller.hpp"
#include "interface/i_display.hpp"
#include "model/shell_layout.hpp"
#include "platform/input_handler.hpp"
#include "render/font_atlas.hpp"
#include "shell/bottom_bar/bottom_bar.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"
#include "shell/top_bar.hpp"

#include <atomic>
#include <functional>
#include <memory>
#include <vector>

namespace nao::app {
    struct SettingsModuleContext {
        RuntimeFlags* flags = nullptr;
        bool use_x11 = false;
        nao::shell::RenderTargetBackend active_target = nao::shell::RenderTargetBackend::X11;
        nao::interface::IDisplay* display = nullptr;
        int* screen_w = nullptr;
        int* screen_h = nullptr;
        nao::model::BarMetricsConfig* metrics = nullptr;
        nao::shell::TopBarConfig* top_bar_cfg = nullptr;
        nao::shell::BottomBarConfig* bar_cfg = nullptr;
        std::vector<nao::shell::AppEntryConfig>* app_entries = nullptr;
        nao::shell::TopBar* top_bar = nullptr;
        nao::shell::BottomBar* bottom_bar = nullptr;
        nao::shell::WindowController* window_controller = nullptr;
        std::shared_ptr<nao::render::FontAtlas> font_atlas;
        std::atomic<bool>* needs_redraw = nullptr;

        std::function<void()> rebuild_taskbar_layout;
        std::function<void(bool)> apply_screen_metrics;
        std::function<void(const std::vector<nao::shell::AppEntryConfig>&)> sync_apps_from_entries;
    };

    std::unique_ptr<nao::shell::SettingsWindow> create_settings_window(
        const nao::model::Rect& bounds,
        const nao::shell::DisplaySettingsState& display_state,
        SettingsModuleContext& ctx
    );

    bool handle_settings_key_event(
        nao::shell::WindowController& window_controller,
        const nao::platform::KeyEvent& ev,
        std::atomic<bool>* needs_redraw
    );
} // namespace nao::app