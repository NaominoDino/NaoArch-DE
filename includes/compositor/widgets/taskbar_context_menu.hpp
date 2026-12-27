#pragma once

#include "model/shell_layout.hpp"

#include <functional>
#include <string>
#include <vector>

namespace nao::shell {
    struct TaskbarMenuItem {
        std::string id;
        std::string label;
        bool enabled = true;
        bool danger = false;
    };

    class TaskbarContextMenu final {
    public:
        using ActionCallback = std::function<void(const std::string& app_id, const std::string& item_id)>;

        bool is_open() const noexcept { return open_; }
        const std::string& app_id() const noexcept { return app_id_; }
        const nao::model::Rect& bounds() const noexcept { return bounds_; }
        const std::vector<TaskbarMenuItem>& items() const noexcept { return items_; }
        int row_height() const noexcept { return row_h_; }
        int hovered_index() const noexcept { return hovered_index_; }

        void open(
            std::string app_id,
            std::vector<TaskbarMenuItem> items,
            nao::model::Rect anchor_slot,
            nao::model::Rect screen_bounds,
            ActionCallback on_action
        );
        void close() noexcept;

        bool contains(double px, double py) const noexcept;
        bool handle_pointer_move(double px, double py) noexcept;
        bool handle_pointer_press(double px, double py);

    private:
        int item_index_at(double px, double py) const noexcept;

        bool open_ = false;
        std::string app_id_;
        std::vector<TaskbarMenuItem> items_;
        nao::model::Rect bounds_{};
        int row_h_ = 28;
        int hovered_index_ = -1;
        ActionCallback on_action_;
    };
} // namespace nao::shell