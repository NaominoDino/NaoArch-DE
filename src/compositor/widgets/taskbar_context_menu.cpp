#include "compositor/widgets/taskbar_context_menu.hpp"

#include <algorithm>
#include <utility>

namespace nao::shell {
    namespace {
        constexpr int kMenuWidth = 196;
        constexpr int kMenuPad = 4;
        constexpr int kScreenMargin = 8;
    } // namespace

    void TaskbarContextMenu::open(
        std::string app_id,
        std::vector<TaskbarMenuItem> items,
        nao::model::Rect anchor_slot,
        nao::model::Rect screen_bounds,
        ActionCallback on_action
    ) {
        if (items.empty()) {
            close();
            return;
        }

        app_id_ = std::move(app_id);
        items_ = std::move(items);
        on_action_ = std::move(on_action);
        hovered_index_ = -1;

        const int menu_w = screen_bounds.w > 0
            ? std::min(kMenuWidth, std::max(120, screen_bounds.w - kScreenMargin * 2))
            : kMenuWidth;
        const int menu_h = kMenuPad * 2 + row_h_ * static_cast<int>(items_.size());

        int x = anchor_slot.x;
        int y = anchor_slot.y - menu_h - 6;

        if (screen_bounds.w > 0) {
            const int min_x = screen_bounds.x + kScreenMargin;
            const int max_x = std::max(min_x, screen_bounds.x + screen_bounds.w - menu_w - kScreenMargin);
            x = std::clamp(x, min_x, max_x);
        }

        if (screen_bounds.h > 0) {
            if (y < screen_bounds.y + kScreenMargin) {
                y = anchor_slot.y + anchor_slot.h + 6;
            }
            const int min_y = screen_bounds.y + kScreenMargin;
            const int max_y = std::max(min_y, screen_bounds.y + screen_bounds.h - menu_h - kScreenMargin);
            y = std::clamp(y, min_y, max_y);
        }

        bounds_ = nao::model::Rect{x, y, menu_w, menu_h};
        open_ = true;
    }

    void TaskbarContextMenu::close() noexcept {
        open_ = false;
        app_id_.clear();
        items_.clear();
        bounds_ = {};
        hovered_index_ = -1;
        on_action_ = nullptr;
    }

    bool TaskbarContextMenu::contains(double px, double py) const noexcept {
        if (!open_ || bounds_.w <= 0 || bounds_.h <= 0) {
            return false;
        }
        return px >= bounds_.x && px < bounds_.x + bounds_.w &&
               py >= bounds_.y && py < bounds_.y + bounds_.h;
    }

    int TaskbarContextMenu::item_index_at(double px, double py) const noexcept {
        if (!contains(px, py)) {
            return -1;
        }
        const int local_y = static_cast<int>(py) - (bounds_.y + kMenuPad);
        if (local_y < 0) {
            return -1;
        }
        const int idx = local_y / row_h_;
        if (idx < 0 || idx >= static_cast<int>(items_.size())) {
            return -1;
        }
        return idx;
    }

    bool TaskbarContextMenu::handle_pointer_move(double px, double py) noexcept {
        if (!open_) {
            return false;
        }
        hovered_index_ = item_index_at(px, py);
        return contains(px, py);
    }

    bool TaskbarContextMenu::handle_pointer_press(double px, double py) {
        if (!open_) {
            return false;
        }

        const int idx = item_index_at(px, py);
        if (idx < 0) {
            close();
            return false;
        }

        const TaskbarMenuItem selected = items_[static_cast<size_t>(idx)];
        const std::string app_id = app_id_;
        const ActionCallback cb = on_action_;

        close();

        if (selected.enabled && cb) {
            cb(app_id, selected.id);
        }
        return true;
    }
} // namespace nao::shell