#pragma once

#include "shell/external_app_watcher.hpp"
#include "shell/top_bar.hpp"

#include <atomic>
#include <string>

namespace nao::app {
    struct TrayModuleContext {
        nao::shell::TopBar* top_bar = nullptr;
        nao::shell::ExternalAppWatcher* external_watcher = nullptr;
        std::atomic<bool>* needs_redraw = nullptr;
    };

    void upsert_top_bar_tray_item(TrayModuleContext& ctx, const nao::shell::TopBarTrayItem& item);
    void remove_top_bar_tray_item(TrayModuleContext& ctx, const std::string& id);
    void wire_external_app_watcher(TrayModuleContext& ctx, bool use_x11, const char* env_display);
    void poll_external_app_watcher(TrayModuleContext& ctx);
} // namespace nao::app