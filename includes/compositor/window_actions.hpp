#pragma once

#include "model/shell_layout.hpp"

#include <cstdint>

namespace nao::shell {
    enum WindowResizeEdges : uint32_t {
        WindowResizeNone   = 0,
        WindowResizeLeft   = 1u << 0,
        WindowResizeRight  = 1u << 1,
        WindowResizeTop    = 1u << 2,
        WindowResizeBottom = 1u << 3,
    };

    struct WindowResizeState {
        bool active = false;
        uint32_t edges = WindowResizeNone;
        int start_px = 0;
        int start_py = 0;
        nao::model::Rect start_bounds{};
    };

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

    uint32_t hit_test_window_resize_edges(
        const nao::model::Rect& bounds,
        double px,
        double py,
        int margin = 8
    ) noexcept;

    void begin_window_resize(
        WindowResizeState& resize_state,
        const nao::model::Rect& bounds,
        double px,
        double py,
        uint32_t edges
    ) noexcept;

    nao::model::Rect compute_window_resized_bounds(
        const WindowResizeState& resize_state,
        double px,
        double py,
        int min_w = 320,
        int min_h = 220,
        const nao::model::Rect& work_area = {}
    ) noexcept;
} // namespace nao::shell