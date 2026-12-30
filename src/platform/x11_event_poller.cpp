#include "platform/x11_event_poller.hpp"
#include "platform/x11_external_window.hpp"

#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <linux/input-event-codes.h>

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

        const nao::shell::X11ExternalWindow* find_top_external_window_at(
            const nao::shell::WindowController& controller,
            double px,
            double py
        ) noexcept {
            const auto& wins = controller.windows();
            for (auto it = wins.rbegin(); it != wins.rend(); ++it) {
                const auto* win = it->get();
                if (win == nullptr || !win->visible()) {
                    continue;
                }
                if (const auto* ext = dynamic_cast<const nao::shell::X11ExternalWindow*>(win)) {
                    if (ext->contains(px, py)) {
                        return ext;
                    }
                }
                if (win->contains(px, py)) {
                    return nullptr;
                }
            }
            return nullptr;
        }

        uint32_t keysym_to_linux_keycode(KeySym ks) noexcept {
            switch (ks) {
                case XK_Escape: return KEY_ESC;
                case XK_Return:
                case XK_KP_Enter: return KEY_ENTER;
                case XK_BackSpace: return KEY_BACKSPACE;
                case XK_Delete:
                case XK_KP_Delete: return KEY_DELETE;
                case XK_Tab:
                case XK_ISO_Left_Tab: return KEY_TAB;
                case XK_space: return KEY_SPACE;

                case XK_Left:
                case XK_KP_Left: return KEY_LEFT;
                case XK_Right:
                case XK_KP_Right: return KEY_RIGHT;
                case XK_Up:
                case XK_KP_Up: return KEY_UP;
                case XK_Down:
                case XK_KP_Down: return KEY_DOWN;
                case XK_Home:
                case XK_KP_Home: return KEY_HOME;
                case XK_End:
                case XK_KP_End: return KEY_END;

                case XK_Shift_L: return KEY_LEFTSHIFT;
                case XK_Shift_R: return KEY_RIGHTSHIFT;
                case XK_Control_L: return KEY_LEFTCTRL;
                case XK_Control_R: return KEY_RIGHTCTRL;
                case XK_Alt_L: return KEY_LEFTALT;
                case XK_Alt_R: return KEY_RIGHTALT;

                case XK_a: case XK_A: return KEY_A;
                case XK_b: case XK_B: return KEY_B;
                case XK_c: case XK_C: return KEY_C;
                case XK_d: case XK_D: return KEY_D;
                case XK_e: case XK_E: return KEY_E;
                case XK_f: case XK_F: return KEY_F;
                case XK_g: case XK_G: return KEY_G;
                case XK_h: case XK_H: return KEY_H;
                case XK_i: case XK_I: return KEY_I;
                case XK_j: case XK_J: return KEY_J;
                case XK_k: case XK_K: return KEY_K;
                case XK_l: case XK_L: return KEY_L;
                case XK_m: case XK_M: return KEY_M;
                case XK_n: case XK_N: return KEY_N;
                case XK_o: case XK_O: return KEY_O;
                case XK_p: case XK_P: return KEY_P;
                case XK_q: case XK_Q: return KEY_Q;
                case XK_r: case XK_R: return KEY_R;
                case XK_s: case XK_S: return KEY_S;
                case XK_t: case XK_T: return KEY_T;
                case XK_u: case XK_U: return KEY_U;
                case XK_v: case XK_V: return KEY_V;
                case XK_w: case XK_W: return KEY_W;
                case XK_x: case XK_X: return KEY_X;
                case XK_y: case XK_Y: return KEY_Y;
                case XK_z: case XK_Z: return KEY_Z;

                case XK_1: case XK_exclam: return KEY_1;
                case XK_2: case XK_at: return KEY_2;
                case XK_3: case XK_numbersign: return KEY_3;
                case XK_4: case XK_dollar: return KEY_4;
                case XK_5: case XK_percent: return KEY_5;
                case XK_6: case XK_asciicircum: return KEY_6;
                case XK_7: case XK_ampersand: return KEY_7;
                case XK_8: case XK_asterisk: return KEY_8;
                case XK_9: case XK_parenleft: return KEY_9;
                case XK_0: case XK_parenright: return KEY_0;

                case XK_minus: case XK_underscore: return KEY_MINUS;
                case XK_equal: case XK_plus: return KEY_EQUAL;
                case XK_bracketleft: case XK_braceleft: return KEY_LEFTBRACE;
                case XK_bracketright: case XK_braceright: return KEY_RIGHTBRACE;
                case XK_backslash: case XK_bar: return KEY_BACKSLASH;
                case XK_semicolon: case XK_colon: return KEY_SEMICOLON;
                case XK_apostrophe: case XK_quotedbl: return KEY_APOSTROPHE;
                case XK_grave: case XK_asciitilde: return KEY_GRAVE;
                case XK_comma: case XK_less: return KEY_COMMA;
                case XK_period: case XK_greater: return KEY_DOT;
                case XK_slash: case XK_question: return KEY_SLASH;
                default: return 0;
            }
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
        // Temporarily disabled while isolating X11 KeyPress delivery; restore if desired.
        // grab_alt_shortcuts(display_.x_display(), display_.x_window());
        (void)&grab_alt_shortcuts;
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

                        const nao::model::Rect initial_bounds{x, y, w, total_h};
                        window_controller.add_window(std::make_unique<nao::shell::X11ExternalWindow>(
                            win_id,
                            title,
                            initial_bounds,
                            dpy,
                            mapped,
                            font_atlas_
                        ));
                        window_controller.show_window(win_id);

                        if (auto* win = window_controller.find_window(win_id)) {
                            const nao::model::Rect applied = win->bounds();
                            win->set_bounds(applied);
                        }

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
                    // Never steal X11 focus on Expose; redrawing must not disrupt external clients.
                    needs_redraw.store(true, std::memory_order_relaxed);
                    break;
                }

                case MotionNotify: {
                    pointer_x = static_cast<double>(ev.xmotion.x);
                    pointer_y = static_cast<double>(ev.xmotion.y);

                    if (callbacks.on_pointer_move && callbacks.on_pointer_move(pointer_x, pointer_y)) {
                        bottom_bar.set_hovered_slot({});
                        needs_redraw.store(true, std::memory_order_relaxed);
                        break;
                    }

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
                        if (callbacks.on_pointer_press && callbacks.on_pointer_press(pointer_x, pointer_y)) {
                            bottom_bar.set_hovered_slot({});
                            needs_redraw.store(true, std::memory_order_relaxed);
                            break;
                        }

                        const auto* clicked_ext =
                            find_top_external_window_at(window_controller, pointer_x, pointer_y);

                        const bool popup_before = window_controller.has_any_open_popup();
                        if (window_controller.handle_pointer_press(pointer_x, pointer_y)) {
                            if (clicked_ext != nullptr) {
                                clicked_ext->focus_client();
                            }
                            needs_redraw.store(true, std::memory_order_relaxed);
                            break;
                        }
                        if (popup_before) {
                            needs_redraw.store(true, std::memory_order_relaxed);
                        }

                        if (!window_controller.contains_any_open_popup(pointer_x, pointer_y)) {
                            if (clicked_ext != nullptr) {
                                window_controller.focus_window(
                                    make_external_window_id(clicked_ext->client_window())
                                );
                                clicked_ext->focus_client();
                                bottom_bar.set_hovered_slot({});
                                needs_redraw.store(true, std::memory_order_relaxed);
                                break;
                            }

                            bool inside_win = false;
                            for (const auto& win : window_controller.windows()) {
                                if (win != nullptr && win->contains(pointer_x, pointer_y)) {
                                    inside_win = true;
                                    break;
                                }
                            }
                            if (!inside_win) {
                                if (!display_.io_error_occurred() && display_.x_window() != 0) {
                                    ::XSetInputFocus(dpy, display_.x_window(), RevertToParent, CurrentTime);
                                }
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
                    } else if (ev.xbutton.button == Button3) {
                        needs_redraw.store(true, std::memory_order_relaxed);
                    } else if (ev.xbutton.button == Button4) {
                        if (callbacks.on_pointer_wheel &&
                            callbacks.on_pointer_wheel(1.0, pointer_x, pointer_y)) {
                            needs_redraw.store(true, std::memory_order_relaxed);
                            break;
                        }
                        if (window_controller.handle_pointer_wheel(1.0)) {
                            needs_redraw.store(true, std::memory_order_relaxed);
                        }
                    } else if (ev.xbutton.button == Button5) {
                        if (callbacks.on_pointer_wheel &&
                            callbacks.on_pointer_wheel(-1.0, pointer_x, pointer_y)) {
                            needs_redraw.store(true, std::memory_order_relaxed);
                            break;
                        }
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
                        if (callbacks.on_pointer_release) {
                            callbacks.on_pointer_release();
                        }
                        window_controller.handle_pointer_release();
                        needs_redraw.store(true, std::memory_order_relaxed);
                    }
                    break;
                }

                case KeyPress: {
                    KeySym ks = NoSymbol;
                    char text_buf[16]{};
                    const int nbytes = ::XLookupString(
                        &ev.xkey,
                        text_buf,
                        sizeof(text_buf) - 1,
                        &ks,
                        nullptr
                    );
                    if (ks == NoSymbol) {
                        ks = ::XkbKeycodeToKeysym(dpy, ev.xkey.keycode, 0, 0);
                    }

                    std::cout << "[x11] KeyPress keycode=" << ev.xkey.keycode
                              << " ks=0x" << std::hex << static_cast<unsigned long>(ks)
                              << std::dec << " nbytes=" << nbytes << "\n";

                    const bool ctrl = (ev.xkey.state & ControlMask) != 0;
                    const bool alt = (ev.xkey.state & Mod1Mask) != 0;
                    const bool shift = (ev.xkey.state & ShiftMask) != 0;

                    if (callbacks.on_key_press &&
                        callbacks.on_key_press(static_cast<uint32_t>(ks), alt)) {
                        needs_redraw.store(true, std::memory_order_relaxed);
                        break;
                    }

                    if (ks == XK_Escape) {
                        if (callbacks.on_escape) {
                            callbacks.on_escape();
                        } else {
                            running.store(false, std::memory_order_relaxed);
                        }
                        break;
                    }

                    if (callbacks.on_key_event) {
                        KeyEvent kev{};
                        kev.state = KeyEvent::State::Pressed;
                        kev.keycode = keysym_to_linux_keycode(ks);
                        kev.ctrl = ctrl;
                        kev.alt = alt;
                        kev.shift = shift;
                        kev.codepoint = (!ctrl && !alt && nbytes > 0 &&
                                         static_cast<unsigned char>(text_buf[0]) >= 0x20 &&
                                         static_cast<unsigned char>(text_buf[0]) != 0x7f)
                            ? static_cast<uint32_t>(static_cast<unsigned char>(text_buf[0]))
                            : 0;
                        callbacks.on_key_event(kev);
                        needs_redraw.store(true, std::memory_order_relaxed);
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