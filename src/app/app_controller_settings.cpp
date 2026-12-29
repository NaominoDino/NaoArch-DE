#include "app/app_controller_settings.hpp"
#include "app/shell_config.hpp"

#include <linux/input-event-codes.h>

#include <iostream>
#include <utility>

namespace nao::app {
    std::unique_ptr<nao::shell::SettingsWindow> create_settings_window(
        const nao::model::Rect& bounds,
        const nao::shell::DisplaySettingsState& display_state,
        SettingsModuleContext& ctx
    ) {
        return std::make_unique<nao::shell::SettingsWindow>(
            bounds,
            *ctx.bar_cfg,
            [&ctx](const nao::shell::BottomBarConfig& updated_cfg) {
                *ctx.bar_cfg = updated_cfg;
                ctx.metrics->bottom_enabled = ctx.bar_cfg->enabled;
                ctx.metrics->bottom_height = ctx.bar_cfg->height;
                ctx.metrics->icon_size = ctx.bar_cfg->icon_size;
                ctx.metrics->spacing = ctx.bar_cfg->spacing;

                if (ctx.bottom_bar != nullptr) {
                    ctx.bottom_bar->set_config(*ctx.bar_cfg);
                }
                if (ctx.rebuild_taskbar_layout) {
                    ctx.rebuild_taskbar_layout();
                }
                if (ctx.needs_redraw != nullptr) {
                    ctx.needs_redraw->store(true, std::memory_order_relaxed);
                }
            },
            ctx.font_atlas,
            display_state,
            [&ctx](const nao::shell::DisplaySettingsState& next_disp) {
                if (next_disp.render_target != ctx.active_target) {
                    const uint32_t target_w = next_disp.width > 0 ? next_disp.width : ctx.display->width();
                    const uint32_t target_h = next_disp.height > 0 ? next_disp.height : ctx.display->height();
                    const uint32_t target_hz = next_disp.refresh_hz > 0 ? next_disp.refresh_hz : ctx.display->refresh_hz();
                    ctx.flags->reexec_width.store(target_w, std::memory_order_relaxed);
                    ctx.flags->reexec_height.store(target_h, std::memory_order_relaxed);
                    ctx.flags->reexec_hz.store(target_hz, std::memory_order_relaxed);
                    ctx.flags->pending_render_target.store(next_disp.render_target, std::memory_order_relaxed);
                    ctx.flags->reexec_requested.store(true, std::memory_order_relaxed);
                    ctx.flags->running.store(false, std::memory_order_relaxed);
                    if (ctx.needs_redraw != nullptr) {
                        ctx.needs_redraw->store(true, std::memory_order_relaxed);
                    }
                    return;
                }

                if (!ctx.display->set_mode(next_disp.width, next_disp.height, next_disp.refresh_hz)) {
                    std::cerr << "[display] set_mode failed for "
                              << next_disp.width << "x" << next_disp.height
                              << "@" << next_disp.refresh_hz << "Hz\n" << std::flush;
                    return;
                }

                *ctx.screen_w = static_cast<int>(ctx.display->width());
                *ctx.screen_h = static_cast<int>(ctx.display->height());
                if (ctx.apply_screen_metrics) {
                    ctx.apply_screen_metrics(true);
                }

                if (auto* win = ctx.window_controller->find_window("settings")) {
                    if (auto* sw = dynamic_cast<nao::shell::SettingsWindow*>(win)) {
                        sw->set_display_state(nao::shell::DisplaySettingsState{
                            ctx.display->width(),
                            ctx.display->height(),
                            ctx.display->refresh_hz(),
                            collect_display_modes(ctx.display->available_modes()),
                            next_disp.render_target
                        });
                    }
                }

                std::cout << "[display] applied " << *ctx.screen_w << "x" << *ctx.screen_h
                          << "@" << ctx.display->refresh_hz() << "Hz\n" << std::flush;
                if (ctx.needs_redraw != nullptr) {
                    ctx.needs_redraw->store(true, std::memory_order_relaxed);
                }
            },
            *ctx.top_bar_cfg,
            [&ctx](const nao::shell::TopBarConfig& updated_top_cfg) {
                *ctx.top_bar_cfg = updated_top_cfg;
                if (ctx.top_bar != nullptr) {
                    ctx.top_bar->set_config(*ctx.top_bar_cfg);
                }
                if (ctx.rebuild_taskbar_layout) {
                    ctx.rebuild_taskbar_layout();
                }
                if (ctx.needs_redraw != nullptr) {
                    ctx.needs_redraw->store(true, std::memory_order_relaxed);
                }
            },
            *ctx.app_entries,
            [&ctx](const std::vector<nao::shell::AppEntryConfig>& updated) {
                if (ctx.sync_apps_from_entries) {
                    ctx.sync_apps_from_entries(updated);
                }
            }
        );
    }

    bool handle_settings_key_event(
        nao::shell::WindowController& window_controller,
        const nao::platform::KeyEvent& ev,
        std::atomic<bool>* needs_redraw
    ) {
        if (ev.state != nao::platform::KeyEvent::State::Pressed) {
            return false;
        }

        auto* win = window_controller.find_window("settings");
        if (win == nullptr || !win->visible()) {
            return false;
        }

        auto* sw = dynamic_cast<nao::shell::SettingsWindow*>(win);
        if (sw == nullptr) {
            return false;
        }

        bool handled = false;
        if (ev.keycode == KEY_BACKSPACE) {
            handled = sw->handle_backspace();
        } else if (ev.keycode == KEY_DELETE) {
            handled = sw->handle_delete();
        } else if (ev.keycode == KEY_LEFT) {
            handled = sw->handle_move_cursor(-1);
        } else if (ev.keycode == KEY_RIGHT) {
            handled = sw->handle_move_cursor(1);
        } else if (ev.keycode == KEY_ENTER || ev.keycode == KEY_KPENTER) {
            handled = sw->handle_submit();
        } else if (ev.codepoint != 0) {
            handled = sw->handle_char(ev.codepoint);
        }

        if (handled && needs_redraw != nullptr) {
            needs_redraw->store(true, std::memory_order_relaxed);
        }
        return handled;
    }
} // namespace nao::app