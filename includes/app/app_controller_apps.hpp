#pragma once

#include "compositor/widgets/taskbar_context_menu.hpp"
#include "compositor/window_controller.hpp"
#include "model/shell_layout.hpp"
#include "platform/input_handler.hpp"
#include "shell/bottom_bar/bottom_bar.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"
#include "shell/external_app_watcher.hpp"
#include "shell/layout.hpp"
#include "compositor/views/settings_window.hpp"

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace nao::app {
    struct AppsModuleContext {
        int screen_w = 0;
        int screen_h = 0;
        nao::model::BarMetricsConfig* metrics = nullptr;
        nao::shell::StandardBarLayoutEngine* layout_engine = nullptr;
        nao::model::ShellLayout* layout = nullptr;
        std::vector<nao::model::AppConfigItem>* apps = nullptr;
        std::unordered_map<std::string, bool>* app_exec_enabled = nullptr;
        std::vector<nao::shell::AppEntryConfig>* app_entries = nullptr;
        nao::shell::BottomBar* bottom_bar = nullptr;
        nao::shell::WindowController* window_controller = nullptr;
        nao::shell::TaskbarContextMenu* context_menu = nullptr;
        nao::shell::ExternalAppWatcher* external_watcher = nullptr;
        std::unique_ptr<nao::platform::InputHandler>* drm_input = nullptr;
        std::atomic<bool>* needs_redraw = nullptr;

        std::function<void(const std::string&)> launch_app_command;
        std::function<void(const std::string&)> remove_top_bar_tray_item;
    };

    void sync_apps_from_entries(
        AppsModuleContext& ctx,
        const std::vector<nao::shell::AppEntryConfig>& updated
    );

    void rebuild_taskbar_layout(AppsModuleContext& ctx);

    void wire_bottom_bar_callbacks(AppsModuleContext& ctx);

    void handle_slot_click(
        AppsModuleContext& ctx,
        const nao::model::AppSlot& slot,
        double px,
        double py
    );

    void open_taskbar_context_menu(
        AppsModuleContext& ctx,
        const nao::model::AppSlot& slot
    );

    void handle_context_menu_action(
        AppsModuleContext& ctx,
        const std::string& app_id,
        const std::string& item_id
    );
} // namespace nao::app