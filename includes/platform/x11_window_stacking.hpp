#pragma once

#include "compositor/window_controller.hpp"
#include "model/shell_layout.hpp"

#include <X11/Xlib.h>
#include <string>
#include <vector>

namespace nao::platform {
    struct X11StackingConfig {
        int top_reserve = 36;
        int bottom_reserve = 0;
        int cascade_step_x = 32;
        int cascade_step_y = 32;
        int overlap_margin = 12;
    };

    class X11WindowStacking {
    public:
        explicit X11WindowStacking(X11StackingConfig config = {}) noexcept;

        void track_window(const std::string& win_id, ::Window xid);
        void untrack_window(const std::string& win_id) noexcept;
        void clear() noexcept;

        nao::model::Rect compute_non_overlapping_bounds(
            const nao::shell::WindowController& controller,
            const std::string& new_win_id,
            const nao::model::Rect& desired_bounds,
            int screen_w,
            int screen_h
        ) const noexcept;

        void restack_all(
            ::Display* dpy,
            ::Window overlay_win,
            const nao::shell::WindowController& controller
        ) const noexcept;

        bool is_window_viewable(::Display* dpy, ::Window xid) const noexcept;

    private:
        struct TrackedEntry {
            std::string id;
            ::Window xid = 0;
        };

        X11StackingConfig config_{};
        std::vector<TrackedEntry> entries_;
    };
} // namespace nao::platform