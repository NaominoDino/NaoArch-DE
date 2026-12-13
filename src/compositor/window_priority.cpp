#include "compositor/window_priority.hpp"

#include <algorithm>
#include <utility>

namespace nao::shell {
    nao::model::Rect DesktopWorkArea::usable_rect() const noexcept {
        if (screen_bounds.w <= 0 || screen_bounds.h <= 0) {
            return screen_bounds;
        }

        const int top = std::max(0, top_reserve);
        const int bottom = std::max(0, bottom_reserve);
        const int usable_y = screen_bounds.y + top;
        const int usable_h = std::max(1, screen_bounds.h - top - bottom);

        return nao::model::Rect{
            screen_bounds.x,
            usable_y,
            screen_bounds.w,
            usable_h
        };
    }

    void WindowPriorityManager::set_work_area(const DesktopWorkArea& work_area) noexcept {
        work_area_ = work_area;
    }

    nao::model::Rect WindowPriorityManager::constrain_window_bounds(
        const nao::model::Rect& candidate,
        const Window& win
    ) const noexcept {
        if (work_area_.screen_bounds.w <= 0 || work_area_.screen_bounds.h <= 0) {
            return candidate;
        }

        const nao::model::Rect area = work_area_.usable_rect();
        if (win.fullscreen()) {
            return area;
        }

        nao::model::Rect out = candidate;
        out.w = std::clamp(out.w, 160, std::max(160, area.w));
        out.h = std::clamp(out.h, 120, std::max(120, area.h));

        const int bar_h = std::max(1, win.title_bar_height());
        const int min_visible_w = std::min(80, out.w);

        const int min_x = area.x - out.w + min_visible_w;
        const int max_x = area.x + area.w - min_visible_w;
        const int min_y = area.y;
        const int max_y = std::max(min_y, area.y + area.h - bar_h);

        out.x = std::clamp(out.x, min_x, std::max(min_x, max_x));
        out.y = std::clamp(out.y, min_y, max_y);
        return out;
    }

    void WindowPriorityManager::apply_priority_to_window(Window& win) const noexcept {
        if (!win.visible() || work_area_.screen_bounds.w <= 0 || work_area_.screen_bounds.h <= 0) {
            return;
        }

        const nao::model::Rect current = win.bounds();
        const nao::model::Rect clamped = constrain_window_bounds(current, win);
        if (clamped.x != current.x || clamped.y != current.y ||
            clamped.w != current.w || clamped.h != current.h) {
            win.set_bounds(clamped);
        }
    }

    void WindowPriorityManager::apply_priority_to_all(
        const std::vector<std::unique_ptr<Window>>& windows
    ) const noexcept {
        for (const auto& win : windows) {
            if (win != nullptr && win->visible()) {
                apply_priority_to_window(*win);
            }
        }
    }

    int WindowPriorityManager::highest_visible_index(
        const std::vector<std::unique_ptr<Window>>& windows
    ) const noexcept {
        for (int i = static_cast<int>(windows.size()) - 1; i >= 0; --i) {
            if (windows[static_cast<size_t>(i)] != nullptr &&
                windows[static_cast<size_t>(i)]->visible()) {
                return i;
            }
        }
        return -1;
    }

    void WindowPriorityManager::promote_window(
        std::vector<std::unique_ptr<Window>>& windows,
        std::string_view id
    ) noexcept {
        int found_idx = -1;
        for (size_t i = 0; i < windows.size(); ++i) {
            if (windows[i] != nullptr && windows[i]->id() == id) {
                found_idx = static_cast<int>(i);
                break;
            }
        }

        if (found_idx < 0) {
            return;
        }

        const size_t idx = static_cast<size_t>(found_idx);
        if (idx + 1 < windows.size()) {
            auto win = std::move(windows[idx]);
            windows.erase(windows.begin() + static_cast<long>(idx));
            windows.push_back(std::move(win));
        }

        const int top_idx = highest_visible_index(windows);
        for (size_t i = 0; i < windows.size(); ++i) {
            if (windows[i] != nullptr) {
                windows[i]->set_focused(static_cast<int>(i) == top_idx);
            }
        }
    }
} // namespace nao::shell