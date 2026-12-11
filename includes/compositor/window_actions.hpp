#pragma once

#include "model/shell_layout.hpp"

namespace nao::shell {
    struct WindowState {
        nao::model::Rect bounds{};
        nao::model::Rect restore_bounds{};
        bool has_restore_bounds = false;
        bool visible = false;
        bool focused = false;
        bool minimized = false;
        bool fullscreen = false;
    };

    void apply_window_minimize(WindowState& state) noexcept;

    void apply_window_toggle_fullscreen(
        WindowState& state,
        const nao::model::Rect& screen_bounds = {}
    ) noexcept;

    void apply_window_exit(WindowState& state) noexcept;
} // namespace nao::shell