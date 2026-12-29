#include "app/app_controller_input_x11.hpp"
#include "app/app_controller_settings.hpp"
#include "platform/x11_display.hpp"
#include "platform/x11_external_window.hpp"

#include <X11/Xlib.h>
#include <iostream>
#include <memory>
#include <string>

namespace nao::app {
    void init_x11_poller(X11InputContext& ctx) {
        if (!ctx.use_x11 || ctx.display == nullptr || ctx.x11_poller == nullptr ||
            ctx.screen_w == nullptr || ctx.screen_h == nullptr) {
            return;
        }
        auto* x11_disp = dynamic_cast<nao::platform::X11Display*>(ctx.display);
        if (x11_disp == nullptr) {
            return;
        }
        *ctx.x11_poller = std::make_unique<nao::platform::X11EventPoller>(
            *x11_disp,
            *ctx.screen_w,
            *ctx.screen_h,
            ctx.font_atlas
        );
    }

    void wire_x11_focus_callback(X11InputContext& ctx) {
        if (ctx.window_controller == nullptr || ctx.display == nullptr) {
            return;
        }

        ctx.window_controller->set_on_focus_changed([&ctx](nao::shell::Window* focused) {
            if (!ctx.use_x11) {
                return;
            }
            if (auto* ext = dynamic_cast<nao::shell::X11ExternalWindow*>(focused)) {
                ext->focus_client();
                return;
            }
            if (auto* x11_disp = dynamic_cast<nao::platform::X11Display*>(ctx.display)) {
                ::Display* dpy = x11_disp->x_display();
                const ::Window win = x11_disp->x_window();
                if (dpy != nullptr && win != 0 && !x11_disp->io_error_occurred()) {
                    ::XSetInputFocus(dpy, win, RevertToParent, CurrentTime);
                    ::XFlush(dpy);
                }
            }
        });
    }

    void poll_x11_events_once(X11InputContext& ctx) {
        if (ctx.x11_poller == nullptr || *ctx.x11_poller == nullptr ||
            ctx.window_controller == nullptr || ctx.bottom_bar == nullptr ||
            ctx.app_slots == nullptr || ctx.shortcuts_cfg == nullptr ||
            ctx.pointer_x == nullptr || ctx.pointer_y == nullptr ||
            ctx.flags == nullptr || ctx.needs_redraw == nullptr ||
            ctx.screen_w == nullptr || ctx.screen_h == nullptr) {
            return;
        }

        nao::platform::X11PollerCallbacks callbacks{
            [&ctx](const nao::model::AppSlot& slot) {
                if (ctx.handle_slot_click) {
                    ctx.handle_slot_click(slot, *ctx.pointer_x, *ctx.pointer_y);
                }
            },
            [&ctx](const std::string& cmd) {
                if (ctx.launch_app_command) {
                    ctx.launch_app_command(cmd);
                }
            },
            [&ctx]() {
                std::cout << "Escape pressed, stopping NaoArch-DE\n" << std::flush;
                ctx.flags->running.store(false, std::memory_order_relaxed);
            },
            [&ctx](uint32_t keysym, bool alt_pressed) -> bool {
                const bool handled = nao::shell::handle_shortcut_key(
                    *ctx.window_controller,
                    *ctx.shortcuts_cfg,
                    keysym,
                    alt_pressed
                );
                if (handled && ctx.rebuild_taskbar_layout) {
                    ctx.rebuild_taskbar_layout();
                }
                return handled;
            },
            [&ctx](const nao::platform::KeyEvent& ev) {
                handle_settings_key_event(*ctx.window_controller, ev, ctx.needs_redraw);
            },
            [&ctx](double x, double y) -> bool {
                const bool bri =
                    ctx.handle_brightness_move ? ctx.handle_brightness_move(x, y) : false;
                const bool snd =
                    ctx.handle_sound_move ? ctx.handle_sound_move(x, y) : false;
                return bri || snd;
            },
            [&ctx](double x, double y) -> bool {
                const bool bri =
                    ctx.handle_brightness_press ? ctx.handle_brightness_press(x, y) : false;
                const bool snd =
                    ctx.handle_sound_press ? ctx.handle_sound_press(x, y) : false;
                return bri || snd;
            },
            [&ctx]() -> bool {
                const bool bri =
                    ctx.handle_brightness_release ? ctx.handle_brightness_release() : false;
                const bool snd =
                    ctx.handle_sound_release ? ctx.handle_sound_release() : false;
                return bri || snd;
            },
            [&ctx](double delta_y, double x, double y) -> bool {
                const bool bri = ctx.handle_brightness_wheel
                    ? ctx.handle_brightness_wheel(delta_y, x, y)
                    : false;
                const bool snd = ctx.handle_sound_wheel
                    ? ctx.handle_sound_wheel(delta_y, x, y)
                    : false;
                return bri || snd;
            }
        };

        const int prev_w = *ctx.screen_w;
        const int prev_h = *ctx.screen_h;
        (*ctx.x11_poller)->poll_events(
            *ctx.window_controller,
            *ctx.bottom_bar,
            *ctx.app_slots,
            *ctx.pointer_x,
            *ctx.pointer_y,
            *ctx.needs_redraw,
            ctx.flags->running,
            callbacks
        );
        if ((*ctx.screen_w != prev_w || *ctx.screen_h != prev_h) && ctx.apply_screen_metrics) {
            ctx.apply_screen_metrics(true);
        }
    }
} // namespace nao::app