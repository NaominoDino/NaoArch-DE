#pragma once

#include "compositor/window.hpp"
#include "model/shell_layout.hpp"

#include <memory>
#include <string_view>
#include <vector>

namespace nao::shell {
    struct DesktopWorkArea {
        int top_reserve = 36;
        int bottom_reserve = 60;
        nao::model::Rect screen_bounds{};

        [[nodiscard]] nao::model::Rect usable_rect() const noexcept;
    };

    class WindowPriorityManager {
    public:
        WindowPriorityManager() = default;

        void set_work_area(const DesktopWorkArea& work_area) noexcept;
        [[nodiscard]] const DesktopWorkArea& work_area() const noexcept { return work_area_; }

        [[nodiscard]] nao::model::Rect constrain_window_bounds(
            const nao::model::Rect& candidate,
            const Window& win
        ) const noexcept;

        void apply_priority_to_window(Window& win) const noexcept;
        void apply_priority_to_all(const std::vector<std::unique_ptr<Window>>& windows) const noexcept;

        [[nodiscard]] int highest_visible_index(
            const std::vector<std::unique_ptr<Window>>& windows
        ) const noexcept;

        void promote_window(
            std::vector<std::unique_ptr<Window>>& windows,
            std::string_view id
        ) noexcept;

    private:
        DesktopWorkArea work_area_{};
    };
} // namespace nao::shell