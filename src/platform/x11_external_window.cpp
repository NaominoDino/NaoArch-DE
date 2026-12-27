#include "platform/x11_external_window.hpp"

#include "compositor/window_control_bar.hpp"

#include <algorithm>
#include <utility>

namespace nao::shell {

namespace {

int g_trapped_x_error = 0;

int trap_x_error_handler(::Display* /*dpy*/, ::XErrorEvent* err) noexcept {
    if (err != nullptr) {
        g_trapped_x_error = err->error_code;
    }
    return 0;
}

void focus_x11_client(::Display* dpy, ::Window win) noexcept {
    if (dpy == nullptr || win == 0) {
        return;
    }

    g_trapped_x_error = 0;
    auto prev_handler = ::XSetErrorHandler(trap_x_error_handler);

    ::XRaiseWindow(dpy, win);
    ::XSetInputFocus(dpy, win, RevertToParent, CurrentTime);

    const ::Atom wm_protocols = ::XInternAtom(dpy, "WM_PROTOCOLS", True);
    const ::Atom wm_take_focus = ::XInternAtom(dpy, "WM_TAKE_FOCUS", True);
    ::Atom* protocols = nullptr;
    int count = 0;

    if (wm_protocols != None && wm_take_focus != None &&
        ::XGetWMProtocols(dpy, win, &protocols, &count) != 0 && protocols != nullptr) {
        for (int i = 0; i < count; ++i) {
            if (protocols[i] == wm_take_focus) {
                ::XEvent ev{};
                ev.xclient.type = ClientMessage;
                ev.xclient.window = win;
                ev.xclient.message_type = wm_protocols;
                ev.xclient.format = 32;
                ev.xclient.data.l[0] = static_cast<long>(wm_take_focus);
                ev.xclient.data.l[1] = CurrentTime;
                ::XSendEvent(dpy, win, False, NoEventMask, &ev);
                break;
            }
        }
        ::XFree(protocols);
    }

    ::XSync(dpy, False);
    ::XSetErrorHandler(prev_handler);
}

} // namespace

X11ExternalWindow::X11ExternalWindow(
    std::string id,
    std::string title,
    nao::model::Rect bounds,
    ::Display* dpy,
    ::Window client_win,
    std::shared_ptr<nao::render::FontAtlas> font_atlas
)
    : Window(std::move(id), std::move(title), bounds),
      dpy_(dpy),
      client_win_(client_win),
      font_atlas_(std::move(font_atlas)) {
    sync_client_geometry();
}

X11ExternalWindow::~X11ExternalWindow() noexcept {
    if (dpy_ != nullptr && client_win_ != 0) {
        ::XFlush(dpy_);
    }
    dpy_ = nullptr;
    client_win_ = 0;
}

void X11ExternalWindow::focus_client() const noexcept {
    if (!state_.visible || dpy_ == nullptr || client_win_ == 0) {
        return;
    }
    focus_x11_client(dpy_, client_win_);
}

void X11ExternalWindow::sync_client_geometry() const noexcept {
    if (dpy_ == nullptr || client_win_ == 0) {
        return;
    }

    const int bar_h = std::min(title_bar_height(), state_.bounds.h);
    const int client_y = state_.bounds.y + bar_h;
    const int client_w = std::max(1, state_.bounds.w);
    const int client_h = std::max(1, state_.bounds.h - bar_h);

    ::XMoveResizeWindow(
        dpy_,
        client_win_,
        state_.bounds.x,
        client_y,
        static_cast<unsigned int>(client_w),
        static_cast<unsigned int>(client_h)
    );
    ::XFlush(dpy_);
}

void X11ExternalWindow::send_wm_delete_or_kill() const noexcept {
    if (dpy_ == nullptr || client_win_ == 0) {
        return;
    }

    const ::Atom wm_protocols = ::XInternAtom(dpy_, "WM_PROTOCOLS", True);
    const ::Atom wm_delete = ::XInternAtom(dpy_, "WM_DELETE_WINDOW", True);

    ::Atom* protocols = nullptr;
    int count = 0;
    bool supports_delete = false;

    if (wm_protocols != None && wm_delete != None &&
        ::XGetWMProtocols(dpy_, client_win_, &protocols, &count) != 0 && protocols != nullptr) {
        for (int i = 0; i < count; ++i) {
            if (protocols[i] == wm_delete) {
                supports_delete = true;
                break;
            }
        }
        ::XFree(protocols);
    }

    if (supports_delete) {
        ::XEvent ev{};
        ev.xclient.type = ClientMessage;
        ev.xclient.window = client_win_;
        ev.xclient.message_type = wm_protocols;
        ev.xclient.format = 32;
        ev.xclient.data.l[0] = static_cast<long>(wm_delete);
        ev.xclient.data.l[1] = CurrentTime;
        ::XSendEvent(dpy_, client_win_, False, NoEventMask, &ev);
    } else {
        ::XKillClient(dpy_, client_win_);
    }
    ::XFlush(dpy_);
}

void X11ExternalWindow::set_bounds(const nao::model::Rect& bounds) noexcept {
    Window::set_bounds(bounds);
    sync_client_geometry();
}

void X11ExternalWindow::set_visible(bool visible) noexcept {
    Window::set_visible(visible);
    if (dpy_ != nullptr && client_win_ != 0) {
        if (visible) {
            ::XMapWindow(dpy_, client_win_);
            sync_client_geometry();
            focus_client();
        } else {
            ::XUnmapWindow(dpy_, client_win_);
            ::XFlush(dpy_);
        }
    }
}

void X11ExternalWindow::minimize() noexcept {
    Window::minimize();
    if (dpy_ != nullptr && client_win_ != 0) {
        ::XUnmapWindow(dpy_, client_win_);
        ::XFlush(dpy_);
    }
}

void X11ExternalWindow::toggle_fullscreen(const nao::model::Rect& screen_bounds) noexcept {
    if (!state_.fullscreen) {
        if (state_.bounds.w > 0 && state_.bounds.h > 0) {
            saved_bounds_ = state_.bounds;
            has_saved_bounds_ = true;
        }
        Window::toggle_fullscreen(screen_bounds);
    } else {
        Window::toggle_fullscreen(screen_bounds);
        if (has_saved_bounds_ && saved_bounds_.w > 0 && saved_bounds_.h > 0) {
            state_.bounds = saved_bounds_;
        }
    }
    state_.focused = true;
    sync_client_geometry();
    focus_client();
}

void X11ExternalWindow::close() noexcept {
    send_wm_delete_or_kill();
    Window::close();
}

void X11ExternalWindow::draw(int screen_w, int screen_h) const {
    if (!state_.visible || !rect_shader_.valid()) {
        return;
    }

    draw_window_control_bar(
        screen_w,
        screen_h,
        state_.bounds,
        rect_shader_,
        fullscreen(),
        hovered_control_action_,
        font_atlas_.get(),
        control_bar_style_
    );
}

} // namespace nao::shell