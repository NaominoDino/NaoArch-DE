#pragma once

#include "compositor/window.hpp"
#include "compositor/window_actions.hpp"
#include "compositor/window_priority.hpp"
#include "model/shell_layout.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace nao::shell {
    class WindowController {
    public:
        using FocusChangedCallback = std::function<void(Window* focused_window)>;

        WindowController() = default;
        explicit WindowController(nao::model::Rect screen_bounds) noexcept;

        void set_on_focus_changed(FocusChangedCallback callback) noexcept {
            on_focus_changed_ = std::move(callback);
        }

        void set_screen_bounds(const nao::model::Rect& screen_bounds) noexcept;
        const nao::model::Rect& screen_bounds() const noexcept { return screen_bounds_; }

        void add_window(std::unique_ptr<Window> window);
        bool remove_window(std::string_view id);
        Window* find_window(std::string_view id) noexcept;
        const Window* find_window(std::string_view id) const noexcept;

        void focus_window(std::string_view id) noexcept;
        void show_window(std::string_view id) noexcept;
        void hide_window(std::string_view id) noexcept;
        void minimize_window(std::string_view id) noexcept;
        void toggle_fullscreen_window(std::string_view id) noexcept;
        void close_window(std::string_view id) noexcept;

        bool has_any_visible_window() const noexcept;
        bool has_any_open_popup() const noexcept;
        bool contains_any_open_popup(double px, double py) const noexcept;
        uint32_t active_resize_edges() const noexcept;
        uint32_t hover_resize_edges(double px, double py) const noexcept;

        bool handle_pointer_move(double px, double py);
        bool handle_pointer_press(double px, double py);
        bool handle_pointer_wheel(double delta_y) noexcept;
        void handle_pointer_release() noexcept;

        void draw(int screen_w, int screen_h) const;

        const std::vector<std::unique_ptr<Window>>& windows() const noexcept { return windows_; }
        void set_bar_reserves(int top_reserve, int bottom_reserve) noexcept;

    private:
        struct DragState {
            bool active = false;
            Window* window = nullptr;
            int offset_x = 0;
            int offset_y = 0;
        };

        struct ResizeDragState {
            Window* window = nullptr;
            WindowResizeState state{};
        };

        void bring_to_front(size_t index) noexcept;
        void sync_focus_flags() noexcept;
        int find_index(std::string_view id) const noexcept;
        nao::model::Rect clamp_dragged_bounds(const nao::model::Rect& candidate, const Window& win) const noexcept;
        void clear_transient_for(const Window* win) noexcept;

        nao::model::Rect screen_bounds_{};
        std::vector<std::unique_ptr<Window>> windows_;
        Window* active_capture_window_ = nullptr;
        DragState drag_state_{};
        ResizeDragState resize_drag_{};
        WindowPriorityManager priority_manager_{};
        FocusChangedCallback on_focus_changed_{};
        Window* last_focused_window_ = nullptr;
    };
} // namespace nao::shell