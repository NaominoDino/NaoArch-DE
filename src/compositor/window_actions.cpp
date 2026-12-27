#include "compositor/window_actions.hpp"

#include <algorithm>

namespace nao::shell {
    void apply_window_minimize(WindowState& state) noexcept {
        state.minimized = true;
        state.visible = false;
        state.focused = false;
    }

    void apply_window_toggle_fullscreen(
        WindowState& state,
        const nao::model::Rect& screen_bounds
    ) noexcept {
        if (!state.fullscreen) {
            if (state.bounds.w > 0 && state.bounds.h > 0) {
                state.restore_bounds = state.bounds;
                state.has_restore_bounds = true;
            }
            if (screen_bounds.w > 0 && screen_bounds.h > 0) {
                state.bounds = screen_bounds;
            }
            state.fullscreen = true;
            state.minimized = false;
            state.visible = true;
            state.focused = true;
        } else {
            if (state.has_restore_bounds &&
                state.restore_bounds.w > 0 &&
                state.restore_bounds.h > 0) {
                state.bounds = state.restore_bounds;
            }
            state.fullscreen = false;
            state.minimized = false;
            state.visible = true;
            state.focused = true;
        }
    }

    void apply_window_exit(WindowState& state) noexcept {
        state.visible = false;
        state.minimized = false;
        state.fullscreen = false;
        state.focused = false;
    }

    uint32_t hit_test_window_resize_edges(
        const nao::model::Rect& bounds,
        double px,
        double py,
        int margin
    ) noexcept {
        if (bounds.w <= 0 || bounds.h <= 0 || margin < 0) {
            return WindowResizeNone;
        }

        const bool near_x = (px >= bounds.x - margin && px <= bounds.x + bounds.w + margin);
        const bool near_y = (py >= bounds.y - margin && py <= bounds.y + bounds.h + margin);
        if (!near_x || !near_y) {
            return WindowResizeNone;
        }

        uint32_t edges = WindowResizeNone;
        if (px <= bounds.x + margin) {
            edges |= WindowResizeLeft;
        } else if (px >= bounds.x + bounds.w - margin) {
            edges |= WindowResizeRight;
        }

        if (py <= bounds.y + margin) {
            edges |= WindowResizeTop;
        } else if (py >= bounds.y + bounds.h - margin) {
            edges |= WindowResizeBottom;
        }

        return edges;
    }

    void begin_window_resize(
        WindowResizeState& resize_state,
        const nao::model::Rect& bounds,
        double px,
        double py,
        uint32_t edges
    ) noexcept {
        if (edges == WindowResizeNone) {
            resize_state = {};
            return;
        }
        resize_state.active = true;
        resize_state.edges = edges;
        resize_state.start_px = static_cast<int>(px);
        resize_state.start_py = static_cast<int>(py);
        resize_state.start_bounds = bounds;
    }

    nao::model::Rect compute_window_resized_bounds(
        const WindowResizeState& resize_state,
        double px,
        double py,
        int min_w,
        int min_h,
        const nao::model::Rect& work_area
    ) noexcept {
        const nao::model::Rect start = resize_state.start_bounds;
        if (!resize_state.active || resize_state.edges == WindowResizeNone) {
            return start;
        }

        const int safe_min_w = std::max(1, min_w);
        const int safe_min_h = std::max(1, min_h);
        const int dx = static_cast<int>(px) - resize_state.start_px;
        const int dy = static_cast<int>(py) - resize_state.start_py;

        nao::model::Rect next = start;
        if (resize_state.edges & WindowResizeLeft) {
            const int max_dx = start.w - safe_min_w;
            const int clamped_dx = std::min(dx, max_dx);
            next.x = start.x + clamped_dx;
            next.w = start.w - clamped_dx;
        } else if (resize_state.edges & WindowResizeRight) {
            next.w = std::max(safe_min_w, start.w + dx);
        }

        if (resize_state.edges & WindowResizeTop) {
            const int max_dy = start.h - safe_min_h;
            const int clamped_dy = std::min(dy, max_dy);
            next.y = start.y + clamped_dy;
            next.h = start.h - clamped_dy;
        } else if (resize_state.edges & WindowResizeBottom) {
            next.h = std::max(safe_min_h, start.h + dy);
        }

        if (work_area.w > 0 && work_area.h > 0) {
            if (next.x < work_area.x) {
                next.x = work_area.x;
            }
            if (next.y < work_area.y) {
                const int diff = work_area.y - next.y;
                next.y = work_area.y;
                if (resize_state.edges & WindowResizeTop) {
                    next.h = std::max(safe_min_h, next.h - diff);
                }
            }
            next.w = std::min(next.w, std::max(safe_min_w, work_area.w));
            next.h = std::min(next.h, std::max(safe_min_h, work_area.h));
            if (next.x + next.w > work_area.x + work_area.w) {
                next.x = std::max(work_area.x, work_area.x + work_area.w - next.w);
            }
            if (next.y + next.h > work_area.y + work_area.h) {
                next.y = std::max(work_area.y, work_area.y + work_area.h - next.h);
            }
        }

        return next;
    }
} // namespace nao::shell