#include "compositor/window_controller.hpp"
#include "compositor/views/settings_window.hpp"

#include <algorithm>
#include <utility>

namespace nao::shell {
    namespace {
        constexpr int kResizeMargin = 8;
        constexpr int kMinWindowW = 320;
        constexpr int kMinWindowH = 220;
    } // namespace

    WindowController::WindowController(nao::model::Rect screen_bounds) noexcept
        : screen_bounds_(screen_bounds) {
        DesktopWorkArea area = priority_manager_.work_area();
        area.screen_bounds = screen_bounds_;
        priority_manager_.set_work_area(area);
    }

    int WindowController::find_index(std::string_view id) const noexcept {
        for (size_t i = 0; i < windows_.size(); ++i) {
            if (windows_[i] != nullptr && windows_[i]->id() == id) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    void WindowController::clear_transient_for(const Window* win) noexcept {
        if (win == nullptr) {
            return;
        }
        if (active_capture_window_ == win) {
            active_capture_window_ = nullptr;
        }
        if (drag_state_.window == win) {
            drag_state_ = {};
        }
        if (resize_drag_.window == win) {
            resize_drag_ = {};
        }
    }

    nao::model::Rect WindowController::clamp_dragged_bounds(
        const nao::model::Rect& candidate,
        const Window& win
    ) const noexcept {
        nao::model::Rect out = candidate;
        if (screen_bounds_.w <= 0 || screen_bounds_.h <= 0) {
            return out;
        }

        const nao::model::Rect work = priority_manager_.work_area().screen_bounds.w > 0
            ? priority_manager_.work_area().usable_rect()
            : screen_bounds_;

        const int bar_h = std::max(1, win.title_bar_height());
        const int min_visible_w = std::min(80, out.w);

        const int min_x = work.x - out.w + min_visible_w;
        const int max_x = work.x + work.w - min_visible_w;
        const int min_y = work.y;
        const int max_y = std::max(min_y, work.y + work.h - bar_h);

        out.x = std::clamp(out.x, min_x, std::max(min_x, max_x));
        out.y = std::clamp(out.y, min_y, max_y);
        return out;
    }

    void WindowController::add_window(std::unique_ptr<Window> window) {
        if (window == nullptr) {
            return;
        }
        const std::string id = window->id();
        remove_window(id);
        windows_.push_back(std::move(window));
        sync_focus_flags();
    }

    bool WindowController::remove_window(std::string_view id) {
        const int idx = find_index(id);
        if (idx < 0) {
            return false;
        }
        clear_transient_for(windows_[static_cast<size_t>(idx)].get());
        windows_.erase(windows_.begin() + idx);
        sync_focus_flags();
        return true;
    }

    Window* WindowController::find_window(std::string_view id) noexcept {
        const int idx = find_index(id);
        return idx >= 0 ? windows_[static_cast<size_t>(idx)].get() : nullptr;
    }

    const Window* WindowController::find_window(std::string_view id) const noexcept {
        const int idx = find_index(id);
        return idx >= 0 ? windows_[static_cast<size_t>(idx)].get() : nullptr;
    }

    void WindowController::bring_to_front(size_t index) noexcept {
        if (index >= windows_.size() || index + 1 == windows_.size()) {
            sync_focus_flags();
            return;
        }
        auto win = std::move(windows_[index]);
        windows_.erase(windows_.begin() + static_cast<long>(index));
        windows_.push_back(std::move(win));
        sync_focus_flags();
    }

    void WindowController::sync_focus_flags() noexcept {
        int top_visible_index = -1;
        for (int i = static_cast<int>(windows_.size()) - 1; i >= 0; --i) {
            if (windows_[static_cast<size_t>(i)] != nullptr &&
                windows_[static_cast<size_t>(i)]->visible()) {
                top_visible_index = i;
                break;
            }
        }

        Window* new_focused = nullptr;
        for (size_t i = 0; i < windows_.size(); ++i) {
            if (windows_[i] == nullptr) {
                continue;
            }
            const bool is_focused = (static_cast<int>(i) == top_visible_index);
            windows_[i]->set_focused(is_focused);
            if (is_focused) {
                new_focused = windows_[i].get();
            }
        }

        bool still_exists = false;
        for (const auto& win : windows_) {
            if (win != nullptr && win.get() == last_focused_window_) {
                still_exists = true;
                break;
            }
        }
        if (!still_exists) {
            last_focused_window_ = nullptr;
        }

        if (new_focused != last_focused_window_) {
            last_focused_window_ = new_focused;
            if (on_focus_changed_) {
                on_focus_changed_(new_focused);
            }
        }
    }

    void WindowController::focus_window(std::string_view id) noexcept {
        const int idx = find_index(id);
        if (idx < 0) {
            return;
        }
        bring_to_front(static_cast<size_t>(idx));
    }

    void WindowController::set_bar_reserves(int top_reserve, int bottom_reserve) noexcept {
        DesktopWorkArea area = priority_manager_.work_area();
        area.top_reserve = top_reserve;
        area.bottom_reserve = bottom_reserve;
        area.screen_bounds = screen_bounds_;
        priority_manager_.set_work_area(area);
        priority_manager_.apply_priority_to_all(windows_);
    }

    void WindowController::set_screen_bounds(const nao::model::Rect& screen_bounds) noexcept {
        screen_bounds_ = screen_bounds;
        DesktopWorkArea area = priority_manager_.work_area();
        area.screen_bounds = screen_bounds_;
        priority_manager_.set_work_area(area);
        priority_manager_.apply_priority_to_all(windows_);
        for (auto& win : windows_) {
            if (auto* settings = dynamic_cast<SettingsWindow*>(win.get())) {
                if (win->visible()) {
                    settings->rebuild_layout();
                }
            }
        }
    }

    void WindowController::show_window(std::string_view id) noexcept {
        const int idx = find_index(id);
        if (idx < 0) {
            return;
        }
        Window* win = windows_[static_cast<size_t>(idx)].get();
        win->set_visible(true);
        priority_manager_.apply_priority_to_window(*win);
        bring_to_front(static_cast<size_t>(idx));
    }

    void WindowController::hide_window(std::string_view id) noexcept {
        if (auto* win = find_window(id)) {
            win->set_visible(false);
            win->set_focused(false);
            clear_transient_for(win);
            sync_focus_flags();
        }
    }

    void WindowController::minimize_window(std::string_view id) noexcept {
        if (auto* win = find_window(id)) {
            win->minimize();
            clear_transient_for(win);
            sync_focus_flags();
        }
    }

    void WindowController::toggle_fullscreen_window(std::string_view id) noexcept {
        const int idx = find_index(id);
        if (idx < 0) {
            return;
        }
        Window* win = windows_[static_cast<size_t>(idx)].get();
        const nao::model::Rect before = win->bounds();
        win->toggle_fullscreen(screen_bounds_);
        if (win->fullscreen()) {
            clear_transient_for(win);
            win->set_bounds(priority_manager_.constrain_window_bounds(screen_bounds_, *win));
        }
        if (win->bounds().x != before.x || win->bounds().y != before.y ||
            win->bounds().w != before.w || win->bounds().h != before.h) {
            if (auto* settings = dynamic_cast<SettingsWindow*>(win)) {
                settings->rebuild_layout();
            }
        }
        bring_to_front(static_cast<size_t>(idx));
    }

    void WindowController::close_window(std::string_view id) noexcept {
        if (auto* win = find_window(id)) {
            win->close();
            clear_transient_for(win);
            sync_focus_flags();
        }
    }

    bool WindowController::has_any_visible_window() const noexcept {
        for (const auto& win : windows_) {
            if (win != nullptr && win->visible()) {
                return true;
            }
        }
        return false;
    }

    bool WindowController::has_any_open_popup() const noexcept {
        for (const auto& win : windows_) {
            if (const auto* settings = dynamic_cast<const SettingsWindow*>(win.get())) {
                if (settings->visible() && settings->has_open_dropdown()) {
                    return true;
                }
            }
        }
        return false;
    }

    bool WindowController::contains_any_open_popup(double px, double py) const noexcept {
        for (auto it = windows_.rbegin(); it != windows_.rend(); ++it) {
            if (const auto* settings = dynamic_cast<const SettingsWindow*>(it->get())) {
                if (settings->visible() && settings->contains_any_open_popup(px, py)) {
                    return true;
                }
            }
        }
        return false;
    }

    uint32_t WindowController::active_resize_edges() const noexcept {
        if (!resize_drag_.state.active ||
            resize_drag_.window == nullptr ||
            !resize_drag_.window->visible() ||
            resize_drag_.window->fullscreen()) {
            return WindowResizeNone;
        }
        return resize_drag_.state.edges;
    }

    uint32_t WindowController::hover_resize_edges(double px, double py) const noexcept {
        const uint32_t active_edges = active_resize_edges();
        if (active_edges != WindowResizeNone) {
            return active_edges;
        }
        if (contains_any_open_popup(px, py)) {
            return WindowResizeNone;
        }

        for (auto it = windows_.rbegin(); it != windows_.rend(); ++it) {
            const Window* win = it->get();
            if (win == nullptr || !win->visible() || win->fullscreen()) {
                continue;
            }
            const auto bar_hit = hit_test_window_control_bar(
                px,
                py,
                win->bounds(),
                win->control_bar_style()
            );
            const bool on_title_buttons =
                (bar_hit == WindowControlAction::Minimize ||
                 bar_hit == WindowControlAction::ToggleFullscreen ||
                 bar_hit == WindowControlAction::Close);
            if (on_title_buttons) {
                return WindowResizeNone;
            }

            const uint32_t edges = hit_test_window_resize_edges(
                win->bounds(),
                px,
                py,
                kResizeMargin
            );
            if (edges != WindowResizeNone) {
                return edges;
            }

            if (win->contains(px, py)) {
                return WindowResizeNone;
            }
        }
        return WindowResizeNone;
    }

    bool WindowController::handle_pointer_move(double px, double py) {
        if (resize_drag_.state.active) {
            if (resize_drag_.window == nullptr ||
                !resize_drag_.window->visible() ||
                resize_drag_.window->fullscreen()) {
                resize_drag_ = {};
            } else {
                const nao::model::Rect work = priority_manager_.work_area().screen_bounds.w > 0
                    ? priority_manager_.work_area().usable_rect()
                    : screen_bounds_;
                const nao::model::Rect next = compute_window_resized_bounds(
                    resize_drag_.state,
                    px,
                    py,
                    kMinWindowW,
                    kMinWindowH,
                    work
                );
                const nao::model::Rect cur = resize_drag_.window->bounds();
                if (next.x != cur.x || next.y != cur.y || next.w != cur.w || next.h != cur.h) {
                    resize_drag_.window->set_bounds(next);
                    if (auto* settings = dynamic_cast<SettingsWindow*>(resize_drag_.window)) {
                        settings->rebuild_layout();
                    }
                }
                return true;
            }
        }

        if (drag_state_.active) {
            if (drag_state_.window == nullptr ||
                !drag_state_.window->visible() ||
                drag_state_.window->fullscreen()) {
                drag_state_ = {};
            } else {
                const nao::model::Rect cur = drag_state_.window->bounds();
                const nao::model::Rect next = clamp_dragged_bounds(
                    nao::model::Rect{
                        static_cast<int>(px) - drag_state_.offset_x,
                        static_cast<int>(py) - drag_state_.offset_y,
                        cur.w,
                        cur.h
                    },
                    *drag_state_.window
                );
                if (next.x != cur.x || next.y != cur.y) {
                    drag_state_.window->set_bounds(next);
                    if (auto* settings = dynamic_cast<SettingsWindow*>(drag_state_.window)) {
                        settings->rebuild_layout();
                    }
                }
                return true;
            }
        }

        if (active_capture_window_ != nullptr) {
            if (!active_capture_window_->visible()) {
                active_capture_window_ = nullptr;
            } else {
                return active_capture_window_->handle_pointer_move(px, py);
            }
        }

        bool consumed = false;
        const bool over_popup = contains_any_open_popup(px, py);

        for (auto it = windows_.rbegin(); it != windows_.rend(); ++it) {
            Window* win = it->get();
            if (win == nullptr || !win->visible()) {
                continue;
            }
            if (!consumed) {
                if (win->handle_pointer_move(px, py)) {
                    consumed = true;
                }
            } else if (!over_popup) {
                win->handle_pointer_move(-1.0, -1.0);
            }
        }
        return consumed;
    }

    bool WindowController::handle_pointer_press(double px, double py) {
        for (size_t rev = 0; rev < windows_.size(); ++rev) {
            const size_t idx = windows_.size() - 1 - rev;
            Window* win = windows_[idx].get();
            if (win == nullptr || !win->visible()) {
                continue;
            }

            if (!win->fullscreen() && !contains_any_open_popup(px, py)) {
                const auto bar_hit = hit_test_window_control_bar(
                    px,
                    py,
                    win->bounds(),
                    win->control_bar_style()
                );
                const uint32_t edges = hit_test_window_resize_edges(
                    win->bounds(),
                    px,
                    py,
                    kResizeMargin
                );
                const bool on_title_buttons =
                    (bar_hit == WindowControlAction::Minimize ||
                    bar_hit == WindowControlAction::ToggleFullscreen ||
                    bar_hit == WindowControlAction::Close);

                if (edges != WindowResizeNone && !on_title_buttons) {
                    if (auto* settings = dynamic_cast<SettingsWindow*>(win)) {
                        settings->handle_pointer_press(-1.0, -1.0);
                    }
                    drag_state_ = {};
                    active_capture_window_ = nullptr;
                    resize_drag_.window = win;
                    begin_window_resize(resize_drag_.state, win->bounds(), px, py, edges);
                    bring_to_front(idx);
                    return true;
                }

                if (win->contains(px, py) && bar_hit == WindowControlAction::DragTitleBar) {
                    if (auto* settings = dynamic_cast<SettingsWindow*>(win)) {
                        // Close open dropdowns when starting a title-bar drag.
                        settings->handle_pointer_press(-1.0, -1.0);
                    }
                    resize_drag_ = {};
                    drag_state_.active = true;
                    drag_state_.window = win;
                    drag_state_.offset_x = static_cast<int>(px) - win->bounds().x;
                    drag_state_.offset_y = static_cast<int>(py) - win->bounds().y;
                    bring_to_front(idx);
                    return true;
                }
            }

            const nao::model::Rect before = win->bounds();
            const bool was_fullscreen = win->fullscreen();

            if (win->handle_pointer_press(px, py)) {
                if (win->fullscreen() != was_fullscreen ||
                    win->bounds().x != before.x || win->bounds().y != before.y ||
                    win->bounds().w != before.w || win->bounds().h != before.h) {
                    if (win->fullscreen() && screen_bounds_.w > 0 && screen_bounds_.h > 0) {
                        win->set_bounds(priority_manager_.constrain_window_bounds(screen_bounds_, *win));
                    }
                    if (auto* settings = dynamic_cast<SettingsWindow*>(win)) {
                        settings->rebuild_layout();
                    }
                }
                if (win->visible()) {
                    bring_to_front(idx);
                } else {
                    clear_transient_for(win);
                    sync_focus_flags();
                }
                return true;
            }
        }
        return false;
    }

    bool WindowController::handle_pointer_wheel(double delta_y) noexcept {
        for (auto it = windows_.rbegin(); it != windows_.rend(); ++it) {
            Window* win = it->get();
            if (win != nullptr && win->visible() && win->handle_pointer_wheel(delta_y)) {
                return true;
            }
        }
        return false;
    }

    void WindowController::handle_pointer_release() noexcept {
        resize_drag_ = {};
        drag_state_ = {};
        active_capture_window_ = nullptr;
        for (auto& win : windows_) {
            if (auto* settings = dynamic_cast<SettingsWindow*>(win.get())) {
                settings->handle_pointer_release();
            }
        }
    }

    void WindowController::draw(int screen_w, int screen_h) const {
        for (const auto& win : windows_) {
            if (win != nullptr && win->visible()) {
                win->draw(screen_w, screen_h);
            }
        }
    }
} // namespace nao::shell