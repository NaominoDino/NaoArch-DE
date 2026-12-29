#include "app/app_controller_input_drm.hpp"
#include "app/app_controller_settings.hpp"

#include <X11/X.h>
#include <X11/keysym.h>
#include <linux/input-event-codes.h>

#include <iostream>
#include <memory>
#include <string>

namespace nao::app {
    namespace {
        std::string find_hovered_slot_id(
            const std::vector<nao::model::AppSlot>& slots,
            double px,
            double py
        ) {
            for (const auto& slot : slots) {
                if (slot.rect.contains(px, py)) {
                    return slot.id;
                }
            }
            return {};
        }

        uint32_t evdev_keycode_to_keysym(uint32_t keycode) noexcept {
            switch (keycode) {
                case KEY_ENTER:
                    return XK_Return;
                case KEY_F4:
                    return XK_F4;
                default:
                    return NoSymbol;
            }
        }
    } // namespace

    void wire_drm_input(DrmInputContext& ctx) {
        if (ctx.drm_input == nullptr || ctx.app_slots == nullptr ||
            ctx.bottom_bar == nullptr || ctx.window_controller == nullptr ||
            ctx.context_menu == nullptr || ctx.shortcuts_cfg == nullptr) {
            return;
        }

        *ctx.drm_input = std::make_unique<nao::platform::InputHandler>(
            ctx.screen_w,
            ctx.screen_h,
            "seat0"
        );
        (*ctx.drm_input)->set_app_slots(*ctx.app_slots);

        (*ctx.drm_input)->set_on_pointer_event([&ctx](const nao::platform::PointerEvent& ev) {
            if (ctx.pointer_x != nullptr) {
                *ctx.pointer_x = ev.x;
            }
            if (ctx.pointer_y != nullptr) {
                *ctx.pointer_y = ev.y;
            }

            if (ev.kind == nao::platform::PointerEvent::Kind::Move) {
                const bool bri_move =
                    ctx.handle_brightness_move ? ctx.handle_brightness_move(ev.x, ev.y) : false;
                const bool snd_move =
                    ctx.handle_sound_move ? ctx.handle_sound_move(ev.x, ev.y) : false;
                if (bri_move || snd_move) {
                    ctx.bottom_bar->set_hovered_slot({});
                    if (ctx.needs_redraw != nullptr) {
                        ctx.needs_redraw->store(true, std::memory_order_relaxed);
                    }
                    return;
                }
                if (ctx.context_menu->handle_pointer_move(ev.x, ev.y)) {
                    ctx.bottom_bar->set_hovered_slot({});
                    if (ctx.needs_redraw != nullptr) {
                        ctx.needs_redraw->store(true, std::memory_order_relaxed);
                    }
                    return;
                }

                const bool popup_open =
                    ctx.window_controller->has_any_open_popup() || ctx.context_menu->is_open();
                if (ctx.window_controller->handle_pointer_move(ev.x, ev.y)) {
                    ctx.bottom_bar->set_hovered_slot({});
                    if (ctx.needs_redraw != nullptr) {
                        ctx.needs_redraw->store(true, std::memory_order_relaxed);
                    }
                    return;
                }

                if (!popup_open) {
                    const std::string next_hovered = find_hovered_slot_id(*ctx.app_slots, ev.x, ev.y);
                    if (next_hovered != ctx.bottom_bar->hovered_slot()) {
                        ctx.bottom_bar->set_hovered_slot(next_hovered);
                    }
                }
                if (ctx.needs_redraw != nullptr) {
                    ctx.needs_redraw->store(true, std::memory_order_relaxed);
                }
            } else if (ev.kind == nao::platform::PointerEvent::Kind::Press &&
                       ev.button == nao::platform::MouseButton::Left) {
                if ((ctx.handle_brightness_press && ctx.handle_brightness_press(ev.x, ev.y)) ||
                    (ctx.handle_sound_press && ctx.handle_sound_press(ev.x, ev.y))) {
                    return;
                }
                if (ctx.context_menu->is_open()) {
                    const bool inside = ctx.context_menu->handle_pointer_press(ev.x, ev.y);
                    if (ctx.needs_redraw != nullptr) {
                        ctx.needs_redraw->store(true, std::memory_order_relaxed);
                    }
                    if (inside) {
                        return;
                    }
                }
                const bool popup_before = ctx.window_controller->has_any_open_popup();
                if (ctx.window_controller->handle_pointer_press(ev.x, ev.y)) {
                    if (ctx.needs_redraw != nullptr) {
                        ctx.needs_redraw->store(true, std::memory_order_relaxed);
                    }
                } else if (popup_before && ctx.needs_redraw != nullptr) {
                    ctx.needs_redraw->store(true, std::memory_order_relaxed);
                }
            } else if (ev.kind == nao::platform::PointerEvent::Kind::Press &&
                       ev.button == nao::platform::MouseButton::Right) {
                const std::string hovered_id = find_hovered_slot_id(*ctx.app_slots, ev.x, ev.y);
                if (!hovered_id.empty() && ctx.open_context_menu) {
                    for (const auto& slot : *ctx.app_slots) {
                        if (slot.id == hovered_id) {
                            ctx.open_context_menu(slot);
                            return;
                        }
                    }
                }
                if (ctx.context_menu->is_open()) {
                    ctx.context_menu->close();
                    if (ctx.needs_redraw != nullptr) {
                        ctx.needs_redraw->store(true, std::memory_order_relaxed);
                    }
                }
            } else if (ev.kind == nao::platform::PointerEvent::Kind::Release) {
                const bool released_bri =
                    ctx.handle_brightness_release ? ctx.handle_brightness_release() : false;
                const bool released_snd =
                    ctx.handle_sound_release ? ctx.handle_sound_release() : false;
                if (ev.button == nao::platform::MouseButton::Left) {
                    ctx.window_controller->handle_pointer_release();
                    if (ctx.needs_redraw != nullptr) {
                        ctx.needs_redraw->store(true, std::memory_order_relaxed);
                    }
                } else if ((released_bri || released_snd) && ctx.needs_redraw != nullptr) {
                    ctx.needs_redraw->store(true, std::memory_order_relaxed);
                }
            }
        });

        (*ctx.drm_input)->set_on_slot_click([&ctx](const nao::model::AppSlot& slot) {
            if (ctx.handle_slot_click && ctx.drm_input != nullptr && *ctx.drm_input != nullptr) {
                ctx.handle_slot_click(
                    slot,
                    (*ctx.drm_input)->pointer().x(),
                    (*ctx.drm_input)->pointer().y()
                );
            }
        });

        (*ctx.drm_input)->set_on_key_event([&ctx](const nao::platform::KeyEvent& ev) {
            const bool pressed = (ev.state == nao::platform::KeyEvent::State::Pressed);
            const bool released = (ev.state == nao::platform::KeyEvent::State::Released);
            if (ev.keycode == KEY_LEFTALT && ctx.left_alt_down != nullptr) {
                *ctx.left_alt_down = pressed ? true : (released ? false : *ctx.left_alt_down);
            } else if (ev.keycode == KEY_RIGHTALT && ctx.right_alt_down != nullptr) {
                *ctx.right_alt_down = pressed ? true : (released ? false : *ctx.right_alt_down);
            }

            if (!pressed) {
                return;
            }

            if (handle_settings_key_event(*ctx.window_controller, ev, ctx.needs_redraw)) {
                return;
            }

            const bool alt_down =
                (ctx.left_alt_down != nullptr && *ctx.left_alt_down) ||
                (ctx.right_alt_down != nullptr && *ctx.right_alt_down);
            const uint32_t ks = evdev_keycode_to_keysym(ev.keycode);
            if (ks != NoSymbol &&
                nao::shell::handle_shortcut_key(
                    *ctx.window_controller,
                    *ctx.shortcuts_cfg,
                    ks,
                    alt_down
                )) {
                if (ctx.rebuild_taskbar_layout) {
                    ctx.rebuild_taskbar_layout();
                }
                if (ctx.needs_redraw != nullptr) {
                    ctx.needs_redraw->store(true, std::memory_order_relaxed);
                }
                return;
            }

            if (ev.keycode == KEY_ESC) {
                std::cout << "Escape pressed, stopping NaoArch-DE\n" << std::flush;
                if (ctx.running != nullptr) {
                    ctx.running->store(false, std::memory_order_relaxed);
                }
            }
        });
    }
} // namespace nao::app