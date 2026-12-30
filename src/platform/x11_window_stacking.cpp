#include "platform/x11_window_stacking.hpp"
#include "platform/x11_external_window.hpp"

#include <algorithm>
#include <utility>

namespace nao::platform {
    namespace {
        bool rects_overlap(const nao::model::Rect& a, const nao::model::Rect& b, int margin) noexcept {
            if (a.w <= 0 || a.h <= 0 || b.w <= 0 || b.h <= 0) {
                return false;
            }
            return !(a.x + a.w + margin <= b.x ||
                    b.x + b.w + margin <= a.x ||
                    a.y + a.h + margin <= b.y ||
                    b.y + b.h + margin <= a.y);
        }

        int trap_stack_x_error(::Display* /*dpy*/, ::XErrorEvent* /*err*/) noexcept {
            return 0;
        }
    } // namespace

    X11WindowStacking::X11WindowStacking(X11StackingConfig config) noexcept
        : config_(config) {}

    void X11WindowStacking::track_window(const std::string& win_id, ::Window xid) {
        if (win_id.empty() || xid == 0) {
            return;
        }
        untrack_window(win_id);
        entries_.push_back(TrackedEntry{win_id, xid});
    }

    void X11WindowStacking::untrack_window(const std::string& win_id) noexcept {
        entries_.erase(
            std::remove_if(entries_.begin(), entries_.end(), [&](const TrackedEntry& e) {
                return e.id == win_id;
            }),
            entries_.end()
        );
    }

    void X11WindowStacking::clear() noexcept {
        entries_.clear();
    }

    nao::model::Rect X11WindowStacking::compute_non_overlapping_bounds(
        const nao::shell::WindowController& controller,
        const std::string& new_win_id,
        const nao::model::Rect& desired_bounds,
        int screen_w,
        int screen_h
    ) const noexcept {
        nao::model::Rect out = desired_bounds;
        if (screen_w <= 0 || screen_h <= 0 || out.w <= 0 || out.h <= 0) {
            return out;
        }

        const int min_y = std::max(0, config_.top_reserve + 8);
        const int max_right = screen_w;
        const int max_bottom = std::max(min_y + 1, screen_h - std::max(0, config_.bottom_reserve));

        const auto& wins = controller.windows();
        bool has_visible_external = false;
        for (const auto& win : wins) {
            if (win == nullptr || !win->visible() || win->id() == new_win_id) {
                continue;
            }
            if (dynamic_cast<const nao::shell::X11ExternalWindow*>(win.get()) != nullptr) {
                has_visible_external = true;
                break;
            }
        }

        if (!has_visible_external) {
            out.x = std::clamp(out.x, 0, std::max(0, max_right - out.w));
            out.y = std::clamp(out.y, min_y, std::max(min_y, max_bottom - out.h));
            return out;
        }

        // Try cascading shifts so the newly opened window does not completely cover prior apps.
        for (int attempt = 0; attempt < 8; ++attempt) {
            bool collides = false;
            for (const auto& win : wins) {
                if (win == nullptr || !win->visible() || win->id() == new_win_id) {
                    continue;
                }
                if (dynamic_cast<const nao::shell::X11ExternalWindow*>(win.get()) == nullptr) {
                    continue;
                }
                if (rects_overlap(out, win->bounds(), config_.overlap_margin)) {
                    collides = true;
                    break;
                }
            }
            if (!collides) {
                break;
            }
            out.x += config_.cascade_step_x;
            out.y += config_.cascade_step_y;
            if (out.x + out.w > max_right) {
                out.x = std::max(0, (attempt % 2 == 0) ? 16 : (screen_w - out.w) / 2);
            }
            if (out.y + out.h > max_bottom) {
                out.y = min_y;
            }
        }

        out.x = std::clamp(out.x, 0, std::max(0, max_right - out.w));
        out.y = std::clamp(out.y, min_y, std::max(min_y, max_bottom - out.h));
        return out;
    }

    void X11WindowStacking::restack_all(
        ::Display* dpy,
        ::Window overlay_win,
        const nao::shell::WindowController& controller
    ) const noexcept {
        if (dpy == nullptr) {
            return;
        }

        std::vector<::Window> stack;
        const auto& wins = controller.windows();
        stack.reserve(wins.size() + 1);

        // Bottom-to-top order for XRestackWindows: oldest/background clients first,
        // focused/top client last, and overlay_win kept above if present.
        for (const auto& win : wins) {
            if (win == nullptr || !win->visible()) {
                continue;
            }
            const auto* ext = dynamic_cast<const nao::shell::X11ExternalWindow*>(win.get());
            if (ext != nullptr && ext->client_window() != 0) {
                stack.push_back(ext->client_window());
            }
        }

        if (overlay_win != 0) {
            stack.push_back(overlay_win);
        }

        if (stack.size() < 2) {
            ::XFlush(dpy);
            return;
        }

        auto prev_handler = ::XSetErrorHandler(trap_stack_x_error);
        ::XRestackWindows(dpy, stack.data(), static_cast<int>(stack.size()));
        ::XFlush(dpy);
        ::XSetErrorHandler(prev_handler);
    }

    bool X11WindowStacking::is_window_viewable(::Display* dpy, ::Window xid) const noexcept {
        if (dpy == nullptr || xid == 0) {
            return false;
        }
        auto prev_handler = ::XSetErrorHandler(trap_stack_x_error);
        ::XWindowAttributes attrs{};
        const int ok = ::XGetWindowAttributes(dpy, xid, &attrs);
        ::XSetErrorHandler(prev_handler);
        return ok != 0 && attrs.map_state == IsViewable;
    }
} // namespace nao::platform