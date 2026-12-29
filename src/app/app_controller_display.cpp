#include "app/app_controller_display.hpp"
#include "app/shell_config.hpp"
#include "platform/display.hpp"
#include "platform/x11_display.hpp"

#include <memory>
#include <string>

namespace nao::app {
    std::unique_ptr<nao::interface::IDisplay> create_display_backend(
        bool use_x11,
        uint32_t init_w,
        uint32_t init_h,
        uint32_t init_hz,
        const char* env_display
    ) {
        if (use_x11) {
            return std::make_unique<nao::platform::X11Display>(
                init_w,
                init_h,
                init_hz,
                "NaoArch-DE (X11)",
                env_display
            );
        }
        return std::make_unique<nao::platform::DrmDisplay>("/dev/dri/card1");
    }

    nao::shell::DisplaySettingsState seed_display_flags_and_state(
        nao::interface::IDisplay& display,
        RuntimeFlags& flags,
        nao::shell::RenderTargetBackend active_target
    ) {
        nao::shell::DisplaySettingsState display_state{
            display.width(),
            display.height(),
            display.refresh_hz(),
            collect_display_modes(display.available_modes()),
            active_target
        };
        flags.pending_render_target.store(display_state.render_target, std::memory_order_relaxed);
        flags.reexec_width.store(display.width(), std::memory_order_relaxed);
        flags.reexec_height.store(display.height(), std::memory_order_relaxed);
        flags.reexec_hz.store(display.refresh_hz(), std::memory_order_relaxed);
        return display_state;
    }

    void apply_screen_metrics(DisplayModuleContext& ctx, bool rebuild_settings) {
        if (ctx.screen_w == nullptr || ctx.screen_h == nullptr || ctx.metrics == nullptr) {
            return;
        }

        const int w = *ctx.screen_w;
        const int h = *ctx.screen_h;

        if (ctx.top_bar != nullptr) {
            ctx.top_bar->set_screen_size(w, h);
            if (ctx.top_bar_cfg != nullptr) {
                ctx.top_bar->set_config(*ctx.top_bar_cfg);
            }
        }
        if (ctx.bottom_bar != nullptr) {
            ctx.bottom_bar->set_screen_size(w, h);
            if (ctx.bar_cfg != nullptr) {
                ctx.bottom_bar->set_config(*ctx.bar_cfg);
            }
        }
        if (ctx.cursor != nullptr) {
            ctx.cursor->set_screen_size(w, h);
        }
        if (ctx.drm_input != nullptr && *ctx.drm_input != nullptr) {
            (*ctx.drm_input)->set_screen_size(w, h);
        }
        if (ctx.window_controller != nullptr) {
            ctx.window_controller->set_screen_bounds(nao::model::Rect{0, 0, w, h});
        }

        if (ctx.rebuild_taskbar_layout) {
            ctx.rebuild_taskbar_layout();
        }
        if (ctx.sync_brightness_popup_layout) {
            ctx.sync_brightness_popup_layout();
        }

        if (!rebuild_settings || ctx.window_controller == nullptr || ctx.settings_bounds == nullptr) {
            return;
        }

        if (auto* win = ctx.window_controller->find_window("settings")) {
            if (!win->fullscreen()) {
                *ctx.settings_bounds = compute_settings_bounds(w, h, *ctx.metrics);
                win->set_bounds(*ctx.settings_bounds);
                if (auto* sw = dynamic_cast<nao::shell::SettingsWindow*>(win)) {
                    sw->rebuild_layout();
                }
            }
        }
    }

    void poll_status_tick(
        DisplayModuleContext& ctx,
        std::chrono::steady_clock::time_point& last_status_poll
    ) {
        using clock_type = std::chrono::steady_clock;
        const auto now = clock_type::now();
        if (now - last_status_poll < std::chrono::seconds(1)) {
            return;
        }
        last_status_poll = now;

        if (ctx.poll_external_watcher) {
            ctx.poll_external_watcher();
        }
        if (ctx.power == nullptr || ctx.clock == nullptr || ctx.bat == nullptr ||
            ctx.brightness_controller == nullptr) {
            return;
        }

        const auto next_clock = ctx.power->format_clock("%H:%M");
        const auto next_bat = ctx.power->read_battery();
        const bool bri_changed = ctx.brightness_controller->poll(false);
        const bool redraw_pending = ctx.needs_redraw != nullptr &&
            ctx.needs_redraw->exchange(false, std::memory_order_relaxed);

        if (next_clock != *ctx.clock ||
            next_bat.capacity != ctx.bat->capacity ||
            next_bat.status != ctx.bat->status ||
            bri_changed ||
            redraw_pending) {
            *ctx.clock = next_clock;
            *ctx.bat = next_bat;
            if (ctx.render_frame) {
                ctx.render_frame();
            }
        }
    }
} // namespace nao::app