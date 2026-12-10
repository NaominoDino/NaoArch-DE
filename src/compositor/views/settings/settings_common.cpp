#include "compositor/views/settings/settings_common.hpp"

#include <algorithm>

namespace nao::shell {
    ScrollbarGeometry compute_scrollbar_geometry(
        const nao::model::Rect& window_bounds,
        int nav_width,
        int total_content_height,
        int scroll_y
    ) noexcept {
        ScrollbarGeometry out{};
        const int pane_top = window_bounds.y + 12;
        const int pane_bottom = window_bounds.y + window_bounds.h - 16;
        const int view_h = std::max(1, pane_bottom - pane_top);
        const int pane_x = window_bounds.x + nav_width + 20;
        const int pane_w = std::max(120, window_bounds.w - nav_width - 46);

        out.content_pane = nao::model::Rect{pane_x, pane_top, pane_w, view_h};
        out.max_scroll_y = std::max(0, total_content_height - view_h);

        if (out.max_scroll_y <= 0) {
            return out;
        }

        const int clamped_scroll = std::clamp(scroll_y, 0, out.max_scroll_y);
        const int track_x = pane_x + pane_w + 6;
        constexpr int kTrackW = 8;
        out.track = nao::model::Rect{track_x, pane_top, kTrackW, view_h};

        const int total_h = view_h + out.max_scroll_y;
        const int thumb_h = std::max(24, (view_h * view_h) / std::max(1, total_h));
        const int max_travel = std::max(1, view_h - thumb_h);
        const int thumb_y = pane_top + (clamped_scroll * max_travel) / out.max_scroll_y;
        out.thumb = nao::model::Rect{track_x, thumb_y, kTrackW, thumb_h};

        return out;
    }

    ScrollbarDragState begin_scrollbar_drag(
        double py,
        int current_scroll_y,
        int max_scroll_y,
        const nao::model::Rect& track,
        const nao::model::Rect& thumb,
        int& out_next_scroll_y
    ) noexcept {
        ScrollbarDragState state{};
        if (max_scroll_y <= 0 || track.h <= 0) {
            out_next_scroll_y = 0;
            return state;
        }

        const int max_travel = std::max(1, track.h - thumb.h);
        const double hit_x = static_cast<double>(thumb.x) + static_cast<double>(thumb.w) * 0.5;
        if (thumb.contains(hit_x, py)) {
            out_next_scroll_y = current_scroll_y;
        } else {
            const int target_thumb_y = std::clamp(
                static_cast<int>(py) - thumb.h / 2,
                track.y,
                track.y + max_travel
            );
            out_next_scroll_y = ((target_thumb_y - track.y) * max_scroll_y) / max_travel;
        }

        state.active = true;
        state.start_py = py;
        state.start_scroll_y = out_next_scroll_y;
        return state;
    }

    int compute_scrollbar_drag_scroll(
        double py,
        const ScrollbarDragState& drag,
        int max_scroll_y,
        const nao::model::Rect& track,
        const nao::model::Rect& thumb
    ) noexcept {
        if (!drag.active || max_scroll_y <= 0) {
            return 0;
        }
        const int max_travel = std::max(1, track.h - thumb.h);
        const double dy = py - drag.start_py;
        const int delta_scroll = static_cast<int>(
            (dy * static_cast<double>(max_scroll_y)) / static_cast<double>(max_travel)
        );
        return std::clamp(drag.start_scroll_y + delta_scroll, 0, max_scroll_y);
    }

    bool rect_overlaps_vertical_pane(const nao::model::Rect& item, const nao::model::Rect& pane) noexcept {
        if (item.w <= 0 || item.h <= 0 || pane.w <= 0 || pane.h <= 0) {
            return false;
        }
        const int pane_top = pane.y;
        const int pane_bottom = pane.y + pane.h;
        return (item.y + item.h) > pane_top && item.y < pane_bottom;
    }

    void append_setting_row(
        PageBuildContext& ctx,
        int& io_raw_y,
        std::string key,
        std::string label,
        std::string value
    ) {
        ctx.rows.push_back(RowEntry{
            std::move(key),
            std::move(label),
            std::move(value),
            nao::model::Rect{ctx.pane_rect.x, io_raw_y, ctx.pane_rect.w, ctx.row_height}
        });
        io_raw_y += ctx.row_height + ctx.row_gap;
    }

    void append_setting_dropdown(
        PageBuildContext& ctx,
        int& io_raw_y,
        std::string key,
        std::string label,
        std::vector<std::string> options,
        int selected_index,
        IDropdownOption::ValueChangedCallback on_changed
    ) {
        auto dd = std::make_unique<DropdownOption>(
            std::move(key),
            std::move(label),
            std::move(options),
            selected_index,
            nao::model::Rect{ctx.pane_rect.x, io_raw_y, ctx.pane_rect.w, ctx.row_height},
            std::move(on_changed),
            ctx.font_atlas
        );
        ctx.dropdowns.push_back(dd.get());
        ctx.widgets.push_back(std::move(dd));
        io_raw_y += ctx.row_height + ctx.row_gap;
    }

    void append_setting_slider(
        PageBuildContext& ctx,
        int& io_raw_y,
        std::string key,
        std::string label,
        int min_val,
        int max_val,
        int cur_val,
        int step,
        std::string unit,
        ISliderControl::ValueChangedCallback on_changed
    ) {
        ctx.widgets.push_back(std::make_unique<SliderControl>(
            std::move(key),
            std::move(label),
            min_val,
            max_val,
            cur_val,
            step,
            std::move(unit),
            nao::model::Rect{ctx.pane_rect.x, io_raw_y, ctx.pane_rect.w, ctx.row_height},
            std::move(on_changed),
            ctx.font_atlas
        ));
        io_raw_y += ctx.row_height + ctx.row_gap;
    }
} // namespace nao::shell