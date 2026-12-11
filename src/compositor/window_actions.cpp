#include "compositor/window_actions.hpp"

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
            state.restore_bounds = state.bounds;
            state.has_restore_bounds = true;
            if (screen_bounds.w > 0 && screen_bounds.h > 0) {
                state.bounds = screen_bounds;
            }
            state.fullscreen = true;
            state.minimized = false;
            state.visible = true;
        } else {
            if (state.has_restore_bounds) {
                state.bounds = state.restore_bounds;
            }
            state.fullscreen = false;
        }
    }

    void apply_window_exit(WindowState& state) noexcept {
        state.visible = false;
        state.minimized = false;
        state.fullscreen = false;
        state.focused = false;
    }
} // namespace nao::shell