#include "platform/x11_event_poller.hpp"
#include "platform/x11_external_window.hpp"

#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

namespace nao::platform {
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

        const nao::model::AppSlot* find_clicked_slot(
            const std::vector<nao::model::AppSlot>& slots,
            double px,
            double py
        ) {
            for (const auto& slot : slots) {
                if (slot.rect.contains(px, py)) {
                    return &slot;
                }
            }
            return nullptr;
        }

        std::string make_external_window_id(::Window xid) {
            return "x11_" + std::to_string(static_cast<unsigned long>(xid));
        }

        std::string query_window_title(::Display* dpy, ::Window xid) {
            if (dpy == nullptr || xid == 0) {
                return "Application";
            }
            char* name_cstr = nullptr;
            if (::XFetchName(dpy, xid, &name_cstr) != 0 && name_cstr != nullptr) {
                std::string title(name_cstr);
                ::XFree(name_cstr);
                if (!title.empty()) {
                    return title;
                }
            }
            return "Application";
        }

        void grab_alt_shortcuts(::Display* dpy, ::Window win) noexcept {
            if (dpy == nullptr || win == 0) {
                return;
            }
            const std::array<KeySym, 2> keysyms{XK_F4, XK_Return};
            const std::array<unsigned int, 4> extra_masks{
                0u,
                LockMask,
                Mod2Mask,
                LockMask | Mod2Mask
            };
            for (KeySym sym : keysyms) {
                const KeyCode kc = ::XKeysymToKeycode(dpy, sym);
                if (kc == 0) {
                    continue;
                }
                for (unsigned int extra : extra_masks) {
                    ::XGrabKey(
                        dpy,
                        static_cast<int>(kc),
                        Mod1Mask | extra,
                        win,
                        True,
                        GrabModeAsync,
                        GrabModeAsync
                    );
                }
            }
            ::XFlush(dpy);
        }
    } // namespace

    X11EventPoller::X11EventPoller(
        X11Display& display,
        int& screen_w,
        int& screen_h,
        std::shared_ptr<nao::render::FontAtlas> font_atlas
    ) noexcept
        : display_(display),
          screen_w_(screen_w),
          screen_h_(screen_h),
          font_atlas_(std::move(font_atlas)) {
        grab_alt_shortcuts(display_.x_display(), display_.x_window());
    }

    X11EventPoller::~X11EventPoller() noexcept {
        ::Display* dpy = display_.x_display();
        if (dpy != nullptr && !display_.io_error_occurred()) {
            if (display_.x_window() != 0) {
                ::XUngrabKey(dpy, AnyKey, AnyModifier, display_.x_window());
            }
            ::XFlush(dpy);
        }
    }

    void X11EventPoller::poll_events(
        nao::shell::WindowController& window_controller,
        nao::shell::BottomBar& bottom_bar,
        const std::vector<nao::model::AppSlot>& app_slots,
        double& pointer_x,
        double& pointer_y,
        std::atomic<bool>& needs_redraw,
        std::atomic<bool>& running,
        const X11PollerCallbacks& callbacks
    ) {
        ::Display* dpy = display_.x_display();
        if (dpy == nullptr) {
            return;
        }

        if (display_.io_error_occurred()) {
            running.store(false, std::memory_order_relaxed);
            return;
        }

        while (::XPending(dpy) > 0) {
            ::XEvent ev{};
            ::XNextEvent(dpy, &ev);

            switch (ev.type) {
                case ConfigureNotify: {
                    if (ev.xconfigure.window != display_.x_window()) {
                        break;
                    }
                    const int next_w = static_cast<int>(ev.xconfigure.width);
                    const int next_h = static_cast<int>(ev.xconfigure.height);
                    const int cur_w = static_cast<int>(display_.width());
                    const int cur_h = static_cast<int>(display_.height());

                    if (next_w > 0 && next_h > 0 &&
                        (next_w != screen_w_ || next_h != screen_h_) &&
                        !(next_w == 1280 && next_h == 720 && (cur_w > 1280 || cur_h > 720))) {
                        screen_w_ = next_w;
                        screen_h_ = next_h;
                        display_.sync_window_size(
                            static_cast<uint32_t>(screen_w_),
                            static_cast<uint32_t>(screen_h_)
                        );
                        window_controller.set_screen_bounds(
                            nao::model::Rect{0, 0, screen_w_, screen_h_}
                        );
                        needs_redraw.store(true, std::memory_order_relaxed);
                    }
                    break;
                }

                case MapNotify: {
                    const ::Window mapped = ev.xmap.window;
                    const ::Window root = DefaultRootWindow(dpy);
                    if (mapped == 0 || mapped == display_.x_window() || mapped == root) {
                        break;
                    }

                    ::XWindowAttributes attrs{};
                    if (::XGetWindowAttributes(dpy, mapped, &attrs) == 0 || attrs.override_redirect) {
                        break;
                    }

                    const std::string win_id = make_external_window_id(mapped);
                    if (window_controller.find_window(win_id) == nullptr) {
                        const std::string title = query_window_title(dpy, mapped);
                        constexpr int kTopBarReserve = 36;
                        constexpr int kBarH = 32;
                        const int w = std::clamp(
                            attrs.width > 0 ? attrs.width : 960,
                            320,
                            std::max(320, screen_w_ - 40)
                        );
                        const int client_h = std::clamp(
                            attrs.height > 0 ? attrs.height : 600,
                            200,
                            std::max(200, screen_h_ - kTopBarReserve - kBarH - 80)
                        );
                        const int total_h = client_h + kBarH;
                        const int x = std::max(0, (screen_w_ - w) / 2);
                        const int y = std::max(kTopBarReserve + 8, (screen_h_ - total_h) / 2);

                        window_controller.add_window(std::make_unique<nao::shell::X11ExternalWindow>(
                            win_id,
                            title,
                            nao::model::Rect{x, y, w, total_h},
                            dpy,
                            mapped,
                            font_atlas_
                        ));
                        window_controller.show_window(win_id);

                        if (display_.x_window() != 0) {
                            ::Window stack_wins[2] = {mapped, display_.x_window()};
                            ::XRestackWindows(dpy, stack_wins, 2);
                            ::XFlush(dpy);
                        }
                        needs_redraw.store(true, std::memory_order_relaxed);
                    }
                    break;
                }

                case DestroyNotify: {
                    const ::Window destroyed = ev.xdestroywindow.window;
                    if (destroyed != 0 && window_controller.remove_window(make_external_window_id(destroyed))) {
                        needs_redraw.store(true, std::memory_order_relaxed);
                    }
                    break;
                }

                case Expose: {
                    needs_redraw.store(true, std::memory_order_relaxed);
                    break;
                }

                case MotionNotify: {
                    pointer_x = static_cast<double>(ev.xmotion.x);
                    pointer_y = static_cast<double>(ev.xmotion.y);

                    const bool popup_open = window_controller.has_any_open_popup();
                    if (window_controller.handle_pointer_move(pointer_x, pointer_y)) {
                        bottom_bar.set_hovered_slot({});
                        needs_redraw.store(true, std::memory_order_relaxed);
                        break;
                    }

                    if (!popup_open) {
                        const std::string next_hovered =
                            find_hovered_slot_id(app_slots, pointer_x, pointer_y);
                        if (next_hovered != bottom_bar.hovered_slot()) {
                            bottom_bar.set_hovered_slot(next_hovered);
                        }
                    }
                    needs_redraw.store(true, std::memory_order_relaxed);
                    break;
                }

                case ButtonPress: {
                    pointer_x = static_cast<double>(ev.xbutton.x);
                    pointer_y = static_cast<double>(ev.xbutton.y);

                    if (ev.xbutton.button == Button1) {
                        const bool popup_before = window_controller.has_any_open_popup();
                        if (window_controller.handle_pointer_press(pointer_x, pointer_y)) {
                            needs_redraw.store(true, std::memory_order_relaxed);
                            break;
                        }
                        if (popup_before) {
                            needs_redraw.store(true, std::memory_order_relaxed);
                        }

                        if (!window_controller.contains_any_open_popup(pointer_x, pointer_y)) {
                            bool inside_win = false;
                            for (const auto& win : window_controller.windows()) {
                                if (win != nullptr && win->contains(pointer_x, pointer_y)) {
                                    inside_win = true;
                                    break;
                                }
                            }
                            if (!inside_win) {
                                if (const auto* slot = find_clicked_slot(app_slots, pointer_x, pointer_y)) {
                                    if (callbacks.on_slot_click) {
                                        callbacks.on_slot_click(*slot);
                                    } else if (slot->id == "settings") {
                                        if (auto* win = window_controller.find_window("settings")) {
                                            if (!win->visible()) {
                                                window_controller.show_window("settings");
                                                bottom_bar.set_hovered_slot({});
                                            } else {
                                                window_controller.hide_window("settings");
                                            }
                                            needs_redraw.store(true, std::memory_order_relaxed);
                                        }
                                    } else if (!slot->exec.empty() && callbacks.on_launch_command) {
                                        callbacks.on_launch_command(slot->exec);
                                    }
                                }
                            }
                        }
                    } else if (ev.xbutton.button == Button4) {
                        if (window_controller.handle_pointer_wheel(1.0)) {
                            needs_redraw.store(true, std::memory_order_relaxed);
                        }
                    } else if (ev.xbutton.button == Button5) {
                        if (window_controller.handle_pointer_wheel(-1.0)) {
                            needs_redraw.store(true, std::memory_order_relaxed);
                        }
                    }
                    break;
                }

                case ButtonRelease: {
                    pointer_x = static_cast<double>(ev.xbutton.x);
                    pointer_y = static_cast<double>(ev.xbutton.y);
                    if (ev.xbutton.button == Button1) {
                        window_controller.handle_pointer_release();
                        needs_redraw.store(true, std::memory_order_relaxed);
                    }
                    break;
                }

                case KeyPress: {
                    KeySym ks = NoSymbol;
                    ::XLookupString(&ev.xkey, nullptr, 0, &ks, nullptr);
                    if (ks == NoSymbol) {
                        ks = ::XkbKeycodeToKeysym(dpy, ev.xkey.keycode, 0, 0);
                    }
                    const bool alt_pressed = (ev.xkey.state & Mod1Mask) != 0;
                    if (callbacks.on_key_press &&
                        callbacks.on_key_press(static_cast<uint32_t>(ks), alt_pressed)) {
                        needs_redraw.store(true, std::memory_order_relaxed);
                        break;
                    }
                    if (ks == XK_Escape) {
                        if (callbacks.on_escape) {
                            callbacks.on_escape();
                        } else {
                            running.store(false, std::memory_order_relaxed);
                        }
                    }
                    break;
                }

                case ClientMessage: {
                    if (static_cast<::Atom>(ev.xclient.data.l[0]) == display_.wm_delete_atom()) {
                        running.store(false, std::memory_order_relaxed);
                    }
                    break;
                }

                default:
                    break;
            }
        }
    }
} // namespace nao::platform