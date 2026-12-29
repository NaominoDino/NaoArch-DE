#include "app/app_controller_tray.hpp"

#include <utility>

namespace nao::app {
    void upsert_top_bar_tray_item(TrayModuleContext& ctx, const nao::shell::TopBarTrayItem& item) {
        if (ctx.top_bar == nullptr) {
            return;
        }
        ctx.top_bar->upsert_tray_item(item);
        if (ctx.needs_redraw != nullptr) {
            ctx.needs_redraw->store(true, std::memory_order_relaxed);
        }
    }

    void remove_top_bar_tray_item(TrayModuleContext& ctx, const std::string& id) {
        if (ctx.top_bar == nullptr) {
            return;
        }
        ctx.top_bar->remove_tray_item(id);
        if (ctx.needs_redraw != nullptr) {
            ctx.needs_redraw->store(true, std::memory_order_relaxed);
        }
    }

    void wire_external_app_watcher(TrayModuleContext& ctx, bool use_x11, const char* env_display) {
        if (ctx.external_watcher == nullptr) {
            return;
        }
        if (use_x11 && env_display != nullptr && env_display[0] != '\0') {
            ctx.external_watcher->set_x11_display_name(env_display);
        }
        ctx.external_watcher->set_on_event([&ctx](const nao::shell::ExternalAppEvent& ev) {
            if (ev.kind == nao::shell::ExternalAppEvent::Kind::Opened) {
                upsert_top_bar_tray_item(ctx, nao::shell::TopBarTrayItem{
                    ev.app.id,
                    ev.app.display_name,
                    0,
                    0.16f,
                    0.34f,
                    0.56f,
                    true
                });
            } else {
                remove_top_bar_tray_item(ctx, ev.app.id);
            }
        });
        ctx.external_watcher->poll();
    }

    void poll_external_app_watcher(TrayModuleContext& ctx) {
        if (ctx.external_watcher != nullptr) {
            ctx.external_watcher->poll();
        }
    }
} // namespace nao::app