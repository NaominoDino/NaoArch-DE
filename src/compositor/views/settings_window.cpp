#include "compositor/views/settings_window.hpp"
#include "compositor/views/settings/bottom_bar/app_widgets.hpp"
#include "compositor/views/settings/bottom_bar/apps_page.hpp"
#include "compositor/views/settings/bottom_bar/bottom_bar_page.hpp"
#include "compositor/views/settings/display_page.hpp"
#include "compositor/views/settings/general_page.hpp"
#include "compositor/views/settings/input_page.hpp"
#include "compositor/views/settings/top_bar_page.hpp"
#include "compositor/views/settings_window_draw.hpp"

#include <algorithm>
#include <string>

namespace nao::shell {
    namespace {
        struct RebuildGuard {
            bool& in_handler;
            bool& pending_rebuild;
            SettingsWindow& win;

            RebuildGuard(bool& h, bool& p, SettingsWindow& w) noexcept
                : in_handler(h), pending_rebuild(p), win(w) {
                in_handler = true;
            }

            ~RebuildGuard() {
                in_handler = false;
                if (pending_rebuild) {
                    pending_rebuild = false;
                    win.rebuild_layout();
                }
            }
        };

        template <typename Container, typename Fn>
        void for_each_ptr(Container& items, Fn&& fn) {
            for (auto& item : items) {
                if (item != nullptr) {
                    fn(*item);
                }
            }
        }
    } // namespace

    SettingsWindow::SettingsWindow(
        nao::model::Rect bounds,
        BottomBarConfig bottom_bar_config,
        BottomBarChangedCallback on_bottom_bar_changed,
        std::shared_ptr<nao::render::FontAtlas> font_atlas,
        DisplaySettingsState display_state,
        DisplayChangedCallback on_display_changed,
        TopBarConfig top_bar_config,
        TopBarChangedCallback on_top_bar_changed,
        std::vector<AppEntryConfig> app_entries,
        AppEntriesChangedCallback on_app_entries_changed
    )
        : Window("settings", "Settings", bounds),
          top_bar_cfg_(top_bar_config),
          on_top_bar_changed_(std::move(on_top_bar_changed)),
          bar_cfg_(bottom_bar_config),
          on_bottom_bar_changed_(std::move(on_bottom_bar_changed)),
          font_atlas_(std::move(font_atlas)),
          display_state_(std::move(display_state)),
          on_display_changed_(std::move(on_display_changed)),
          app_entries_(std::move(app_entries)),
          on_app_entries_changed_(std::move(on_app_entries_changed)) {
        register_default_pages();
        rebuild_layout();
    }

    SettingsWindow::~SettingsWindow() = default;

    void SettingsWindow::register_default_pages() {
        page_builders_.clear();
        page_builders_.push_back(std::make_unique<GeneralPageBuilder>());
        page_builders_.push_back(std::make_unique<TopBarPageBuilder>());
        page_builders_.push_back(std::make_unique<BottomBarPageBuilder>());
        page_builders_.push_back(std::make_unique<DisplayPageBuilder>());
        page_builders_.push_back(std::make_unique<InputPageBuilder>());
        page_builders_.push_back(std::make_unique<AppsPageBuilder>());
    }

    const ISettingsPageBuilder* SettingsWindow::find_page_builder(SettingsPage page) const noexcept {
        for (const auto& builder : page_builders_) {
            if (builder != nullptr && builder->page() == page) {
                return builder.get();
            }
        }
        return nullptr;
    }

    void SettingsWindow::schedule_or_rebuild() {
        if (handling_pointer_) {
            pending_rebuild_ = true;
        } else {
            rebuild_layout();
        }
    }

    void SettingsWindow::set_top_bar_config(const TopBarConfig& cfg) {
        top_bar_cfg_ = cfg;
        schedule_or_rebuild();
    }

    void SettingsWindow::set_bottom_bar_config(const BottomBarConfig& cfg) {
        bar_cfg_ = cfg;
        schedule_or_rebuild();
    }

    void SettingsWindow::set_display_state(DisplaySettingsState state) {
        display_state_ = std::move(state);
        schedule_or_rebuild();
    }

    void SettingsWindow::set_app_entries(std::vector<AppEntryConfig> entries) {
        app_entries_ = std::move(entries);
        schedule_or_rebuild();
    }

    void SettingsWindow::set_bottom_bar_submenu_open(bool open) noexcept {
        if (bottom_bar_submenu_open_ == open) {
            return;
        }
        bottom_bar_submenu_open_ = open;
        schedule_or_rebuild();
    }

    void SettingsWindow::open_apps_page() noexcept {
        bottom_bar_submenu_open_ = true;
        if (active_page_ != SettingsPage::Apps) {
            active_page_ = SettingsPage::Apps;
            scroll_y_ = 0;
            scrollbar_drag_ = {};
            row_hover_.clear();
            capturing_widget_ = nullptr;
        }
        icon_picker_.close();
        rebuild_layout();
    }

    void SettingsWindow::set_active_page(SettingsPage page) noexcept {
        if (page == SettingsPage::Apps) {
            bottom_bar_submenu_open_ = true;
        }
        if (active_page_ == page) {
            return;
        }
        active_page_ = page;
        scroll_y_ = 0;
        scrollbar_drag_ = {};
        row_hover_.clear();
        capturing_widget_ = nullptr;
        icon_picker_.close();
        rebuild_layout();
    }

    void SettingsWindow::set_scroll_y(int y) noexcept {
        if (max_scroll_y_ <= 0) {
            if (scroll_y_ != 0) {
                scroll_y_ = 0;
                rebuild_layout();
            }
            return;
        }
        const int clamped = std::clamp(y, 0, max_scroll_y_);
        if (clamped != scroll_y_) {
            scroll_y_ = clamped;
            rebuild_layout();
        }
    }

    void SettingsWindow::scroll_by(int dy) noexcept {
        set_scroll_y(scroll_y_ + dy);
    }

    bool SettingsWindow::has_open_dropdown() const noexcept {
        if (icon_picker_.is_open()) {
            return true;
        }
        for (const auto* dd : dropdowns_) {
            if (dd != nullptr && dd->is_open()) {
                return true;
            }
        }
        return false;
    }

    bool SettingsWindow::contains_any_open_popup(double px, double py) const noexcept {
        if (icon_picker_.contains(px, py)) {
            return true;
        }
        for (const auto* dd : dropdowns_) {
            if (dd != nullptr && dd->contains_popup(px, py)) {
                return true;
            }
        }
        return false;
    }

    void SettingsWindow::close_other_dropdowns(const IDropdownOption* keep_open) noexcept {
        for_each_ptr(dropdowns_, [&](IDropdownOption& dd) {
            if (&dd != keep_open) {
                dd.close();
            }
        });
    }

    void SettingsWindow::clear_other_input_focus(const ISettingsWidget* keep_focused) noexcept {
        for_each_ptr(widgets_, [&](ISettingsWidget& widget) {
            if (&widget == keep_focused) {
                return;
            }
            if (auto* input = dynamic_cast<InputBoxSettingsWidget*>(&widget)) {
                input->set_focused(false);
            }
        });
    }

    void SettingsWindow::open_icon_picker_popup(const std::string& app_id, nao::model::Rect anchor) {
        auto it = std::find_if(
            app_entries_.begin(),
            app_entries_.end(),
            [&](const AppEntryConfig& e) { return e.id == app_id; }
        );
        const std::string exec_cmd = (it != app_entries_.end()) ? it->exec : std::string{};
        const std::string current_icon = (it != app_entries_.end()) ? it->icon : std::string{};

        close_other_dropdowns(nullptr);
        clear_other_input_focus(nullptr);
        capturing_widget_ = nullptr;
        scrollbar_drag_ = {};

        icon_picker_.open(
            app_id,
            exec_cmd,
            current_icon,
            anchor,
            bounds_,
            title_bar_height(),
            [this](const std::string& target_id, const std::string& chosen_path) {
                auto entry_it = std::find_if(
                    app_entries_.begin(),
                    app_entries_.end(),
                    [&](const AppEntryConfig& e) { return e.id == target_id; }
                );
                if (entry_it != app_entries_.end()) {
                    entry_it->icon = chosen_path;
                    if (on_app_entries_changed_) {
                        on_app_entries_changed_(app_entries_);
                    }
                }
                schedule_or_rebuild();
            }
        );
        schedule_or_rebuild();
    }

    PageBuildContext SettingsWindow::make_page_context(
        const nao::model::Rect& pane,
        int row_h,
        int row_gap
    ) {
        return PageBuildContext{
            pane,
            row_h,
            row_gap,
            font_atlas_,
            rows_,
            widgets_,
            dropdowns_,
            top_bar_cfg_,
            [this]() {
                if (on_top_bar_changed_) {
                    on_top_bar_changed_(top_bar_cfg_);
                }
            },
            bar_cfg_,
            [this]() {
                if (on_bottom_bar_changed_) {
                    on_bottom_bar_changed_(bar_cfg_);
                }
            },
            display_state_,
            [this]() {
                if (on_display_changed_) {
                    on_display_changed_(display_state_);
                }
            },
            app_entries_,
            [this]() {
                if (on_app_entries_changed_) {
                    on_app_entries_changed_(app_entries_);
                }
            },
            [this](const std::string& app_id, nao::model::Rect anchor) {
                open_icon_picker_popup(app_id, anchor);
            },
            [this]() { schedule_or_rebuild(); }
        };
    }

    void SettingsWindow::rebuild_layout() {
        std::string active_capture_key;
        bool was_dragging_slider = false;
        if (capturing_widget_ != nullptr) {
            active_capture_key = capturing_widget_->key();
            if (const auto* slider = dynamic_cast<const ISliderControl*>(capturing_widget_)) {
                was_dragging_slider = slider->dragging();
            }
        }

        std::string focused_input_key;
        for (const auto& widget : widgets_) {
            if (const auto* input = dynamic_cast<const InputBoxSettingsWidget*>(widget.get())) {
                if (input->focused()) {
                    focused_input_key = input->key();
                    break;
                }
            }
        }

        const int top_bar_h = title_bar_height();

        const bool show_apps_submenu =
            bottom_bar_submenu_open_ ||
            active_page_ == SettingsPage::BottomBar ||
            active_page_ == SettingsPage::Apps;

        nav_items_.clear();
        nav_items_.push_back({SettingsPage::General, "General", {}});
        nav_items_.push_back({SettingsPage::TopBar, "Top Bar", {}});
        nav_items_.push_back({
            SettingsPage::BottomBar,
            show_apps_submenu ? "Bottom Bar v" : "Bottom Bar >",
            {}
        });
        if (show_apps_submenu) {
            nav_items_.push_back({SettingsPage::Apps, "  Apps", {}});
        }
        nav_items_.push_back({SettingsPage::Display, "Display", {}});
        nav_items_.push_back({SettingsPage::Input, "Input", {}});

        const int left_x = bounds_.x + 12;
        int cur_y = bounds_.y + top_bar_h + 12;
        const int item_w = std::max(80, nav_width_ - 24);
        for (auto& nav : nav_items_) {
            const bool is_sub = (nav.page == SettingsPage::Apps);
            const int x = is_sub ? (left_x + 14) : left_x;
            const int w = is_sub ? std::max(64, item_w - 14) : item_w;
            const int h = is_sub ? std::max(32, nav_item_height_ - 8) : nav_item_height_;
            nav.rect = nao::model::Rect{x, cur_y, w, h};
            cur_y += h + (is_sub ? 6 : 8);
        }

        rows_.clear();
        widgets_.clear();
        dropdowns_.clear();
        capturing_widget_ = nullptr;

        const int pane_top = bounds_.y + top_bar_h + 8;
        const int pane_x = bounds_.x + nav_width_ + 20;
        const int pane_w = std::max(120, bounds_.w - nav_width_ - 46);
        constexpr int kRowH = 48;
        constexpr int kRowGap = 10;

        nao::model::Rect base_pane{
            pane_x,
            pane_top,
            pane_w,
            std::max(1, bounds_.h - top_bar_h - 20)
        };
        int raw_y = pane_top;

        PageBuildContext ctx = make_page_context(base_pane, kRowH, kRowGap);
        if (const auto* builder = find_page_builder(active_page_)) {
            builder->build(ctx, raw_y);
        }

        for_each_ptr(widgets_, [this](ISettingsWidget& widget) {
            widget.set_on_any_changed([this]() {
                if (active_page_ == SettingsPage::TopBar && on_top_bar_changed_) {
                    on_top_bar_changed_(top_bar_cfg_);
                } else if (active_page_ == SettingsPage::BottomBar && on_bottom_bar_changed_) {
                    on_bottom_bar_changed_(bar_cfg_);
                } else if (active_page_ == SettingsPage::Display && on_display_changed_) {
                    on_display_changed_(display_state_);
                }
                schedule_or_rebuild();
            });
        });

        const int total_content_h = std::max(0, (raw_y - kRowGap) - pane_top);
        nao::model::Rect content_area{
            bounds_.x,
            bounds_.y + top_bar_h,
            bounds_.w,
            std::max(1, bounds_.h - top_bar_h)
        };
        const ScrollbarGeometry geom = compute_scrollbar_geometry(content_area, nav_width_, total_content_h, scroll_y_);
        content_pane_rect_ = geom.content_pane;
        max_scroll_y_ = geom.max_scroll_y;
        scroll_y_ = std::clamp(scroll_y_, 0, max_scroll_y_);
        scrollbar_track_rect_ = geom.track;
        scrollbar_thumb_rect_ = geom.thumb;

        if (scroll_y_ > 0) {
            for (auto& row : rows_) {
                row.rect.y -= scroll_y_;
            }
            for_each_ptr(widgets_, [this](ISettingsWidget& widget) {
                auto wb = widget.bounds();
                wb.y -= scroll_y_;
                widget.set_bounds(wb);
            });
        }

        if (!focused_input_key.empty()) {
            for_each_ptr(widgets_, [&](ISettingsWidget& widget) {
                if (auto* input = dynamic_cast<InputBoxSettingsWidget*>(&widget)) {
                    if (input->key() == focused_input_key) {
                        input->set_focused(true);
                    }
                }
            });
        }

        if (!active_capture_key.empty()) {
            for_each_ptr(widgets_, [&](ISettingsWidget& widget) {
                if (capturing_widget_ == nullptr && widget.key() == active_capture_key) {
                    capturing_widget_ = &widget;
                    if (was_dragging_slider) {
                        if (auto* slider = dynamic_cast<ISliderControl*>(&widget)) {
                            slider->set_dragging(true);
                        }
                    }
                }
            });
        }
    }

    void SettingsWindow::activate_setting_row(const std::string& key) {
        if (key == "bar.enabled") {
            bar_cfg_.enabled = !bar_cfg_.enabled;
            rebuild_layout();
            if (on_bottom_bar_changed_) {
                on_bottom_bar_changed_(bar_cfg_);
            }
        }
    }

    bool SettingsWindow::handle_pointer_move(double px, double py) {
        RebuildGuard guard(handling_pointer_, pending_rebuild_, *this);

        if (icon_picker_.is_open()) {
            nav_hover_.clear();
            row_hover_.clear();
            return icon_picker_.handle_pointer_move(px, py);
        }

        if (scrollbar_drag_.active) {
            set_scroll_y(compute_scrollbar_drag_scroll(
                py,
                scrollbar_drag_,
                max_scroll_y_,
                scrollbar_track_rect_,
                scrollbar_thumb_rect_
            ));
            return true;
        }

        if (capturing_widget_ != nullptr) {
            ISettingsWidget* active = capturing_widget_;
            active->handle_pointer_move(px, py);
            if (!active->is_capturing_pointer()) {
                capturing_widget_ = nullptr;
            }
            return true;
        }

        for (auto& widget : widgets_) {
            if (widget != nullptr && widget->is_capturing_pointer()) {
                capturing_widget_ = widget.get();
                widget->handle_pointer_move(px, py);
                if (!widget->is_capturing_pointer()) {
                    capturing_widget_ = nullptr;
                }
                return true;
            }
        }

        const bool in_win = contains(px, py);
        const bool in_popup = contains_any_open_popup(px, py);

        nav_hover_.clear();
        row_hover_.clear();

        if (!in_win && !in_popup) {
            hovered_control_action_ = WindowControlAction::None;
            for_each_ptr(widgets_, [px, py](ISettingsWidget& w) { w.handle_pointer_move(px, py); });
            return false;
        }

        if (in_win && handle_control_bar_move(px, py) != WindowControlAction::None) {
            return true;
        }

        if (in_win && !in_popup) {
            nav_hover_.update(nav_items_.data(), nav_items_.size(), px, py);
            for (size_t i = 0; i < rows_.size(); ++i) {
                if (rect_overlaps_vertical_pane(rows_[i].rect, content_pane_rect_) && rows_[i].rect.contains(px, py)) {
                    row_hover_.update(rows_.data(), rows_.size(), px, py);
                    break;
                }
            }
        }

        for_each_ptr(widgets_, [&](ISettingsWidget& widget) {
            if (!in_win || in_popup) {
                if (dynamic_cast<IDropdownOption*>(&widget) != nullptr) {
                    widget.handle_pointer_move(px, py);
                }
            } else if (rect_overlaps_vertical_pane(widget.bounds(), content_pane_rect_) || widget.is_open()) {
                widget.handle_pointer_move(px, py);
            }
        });

        return true;
    }

    bool SettingsWindow::handle_pointer_press(double px, double py) {
        RebuildGuard guard(handling_pointer_, pending_rebuild_, *this);

        if (icon_picker_.is_open()) {
            return icon_picker_.handle_pointer_press(px, py);
        }

        const bool in_win = contains(px, py);
        const bool in_popup = contains_any_open_popup(px, py);

        if (!in_win && !in_popup) {
            for_each_ptr(widgets_, [](ISettingsWidget& w) { w.close(); });
            clear_other_input_focus(nullptr);
            capturing_widget_ = nullptr;
            scrollbar_drag_ = {};
            return false;
        }

        const nao::model::Rect old_bounds = bounds_;
        if (in_win && handle_control_bar_press(px, py)) {
            close_other_dropdowns(nullptr);
            clear_other_input_focus(nullptr);
            capturing_widget_ = nullptr;
            scrollbar_drag_ = {};
            if (bounds_.x != old_bounds.x || bounds_.y != old_bounds.y ||
                bounds_.w != old_bounds.w || bounds_.h != old_bounds.h) {
                scroll_y_ = 0;
                rebuild_layout();
            }
            return true;
        }

        auto try_press_widget = [&](ISettingsWidget& widget, bool popup_only) -> bool {
            if (popup_only && !widget.contains_popup(px, py)) {
                return false;
            }
            if (!popup_only && !rect_overlaps_vertical_pane(widget.bounds(), content_pane_rect_) && !widget.is_open()) {
                return false;
            }
            if (!widget.handle_pointer_press(px, py)) {
                return false;
            }
            close_other_dropdowns(dynamic_cast<IDropdownOption*>(&widget));
            clear_other_input_focus(&widget);
            capturing_widget_ = widget.is_capturing_pointer() ? &widget : nullptr;
            return true;
        };

        if (in_popup) {
            for (auto& widget : widgets_) {
                if (widget != nullptr && try_press_widget(*widget, true)) {
                    return true;
                }
            }
        }

        if (max_scroll_y_ > 0 && scrollbar_track_rect_.contains(px, py)) {
            close_other_dropdowns(nullptr);
            clear_other_input_focus(nullptr);
            capturing_widget_ = nullptr;
            int next_scroll = scroll_y_;
            scrollbar_drag_ = begin_scrollbar_drag(
                py,
                scroll_y_,
                max_scroll_y_,
                scrollbar_track_rect_,
                scrollbar_thumb_rect_,
                next_scroll
            );
            if (next_scroll != scroll_y_) {
                set_scroll_y(next_scroll);
                scrollbar_drag_.start_scroll_y = scroll_y_;
            }
            return true;
        }

        for (const auto& nav : nav_items_) {
            if (nav.rect.contains(px, py)) {
                clear_other_input_focus(nullptr);
                if (nav.page == SettingsPage::BottomBar) {
                    if (active_page_ == SettingsPage::BottomBar) {
                        bottom_bar_submenu_open_ = !bottom_bar_submenu_open_;
                        rebuild_layout();
                    } else {
                        bottom_bar_submenu_open_ = true;
                        set_active_page(SettingsPage::BottomBar);
                    }
                } else if (nav.page == SettingsPage::Apps) {
                    open_apps_page();
                } else {
                    set_active_page(nav.page);
                }
                return true;
            }
        }

        for (auto& widget : widgets_) {
            if (widget != nullptr && try_press_widget(*widget, false)) {
                return true;
            }
        }

        for (const auto& row : rows_) {
            if (rect_overlaps_vertical_pane(row.rect, content_pane_rect_) && row.rect.contains(px, py)) {
                clear_other_input_focus(nullptr);
                activate_setting_row(row.key);
                return true;
            }
        }

        clear_other_input_focus(nullptr);
        return true;
    }

    bool SettingsWindow::handle_pointer_wheel(double delta_y) noexcept {
        if (icon_picker_.is_open()) {
            return icon_picker_.handle_pointer_wheel(delta_y);
        }

        for (auto& widget : widgets_) {
            if (widget != nullptr && widget->is_open() && widget->handle_pointer_wheel(delta_y)) {
                return true;
            }
        }
        if (max_scroll_y_ > 0 && delta_y != 0.0) {
            const int step = static_cast<int>(-delta_y * 36.0);
            scroll_by(step != 0 ? step : (delta_y > 0.0 ? -36 : 36));
            return true;
        }
        return false;
    }

    void SettingsWindow::handle_pointer_release() noexcept {
        scrollbar_drag_ = {};
        for_each_ptr(widgets_, [](ISettingsWidget& w) { w.handle_pointer_release(); });
        capturing_widget_ = nullptr;
    }

    bool SettingsWindow::handle_char(uint32_t codepoint) {
        RebuildGuard guard(handling_pointer_, pending_rebuild_, *this);
        if (icon_picker_.handle_char(codepoint)) {
            return true;
        }

        for (auto& widget : widgets_) {
            if (auto* input = dynamic_cast<InputBoxSettingsWidget*>(widget.get())) {
                if (input->focused() && input->handle_char(codepoint)) {
                    return true;
                }
            }
        }
        return false;
    }

    bool SettingsWindow::handle_backspace() {
        RebuildGuard guard(handling_pointer_, pending_rebuild_, *this);
        if (icon_picker_.handle_backspace()) {
            return true;
        }

        for (auto& widget : widgets_) {
            if (auto* input = dynamic_cast<InputBoxSettingsWidget*>(widget.get())) {
                if (input->focused() && input->handle_backspace()) {
                    return true;
                }
            }
        }
        return false;
    }

    bool SettingsWindow::handle_delete() {
        RebuildGuard guard(handling_pointer_, pending_rebuild_, *this);
        if (icon_picker_.handle_delete()) {
            return true;
        }

        for (auto& widget : widgets_) {
            if (auto* input = dynamic_cast<InputBoxSettingsWidget*>(widget.get())) {
                if (input->focused() && input->handle_delete()) {
                    return true;
                }
            }
        }
        return false;
    }

    bool SettingsWindow::handle_move_cursor(int delta) {
        RebuildGuard guard(handling_pointer_, pending_rebuild_, *this);
        if (icon_picker_.handle_move_cursor(delta)) {
            return true;
        }

        for (auto& widget : widgets_) {
            if (auto* input = dynamic_cast<InputBoxSettingsWidget*>(widget.get())) {
                if (input->focused() && input->handle_move_cursor(delta)) {
                    return true;
                }
            }
        }
        return false;
    }

    bool SettingsWindow::handle_submit() {
        RebuildGuard guard(handling_pointer_, pending_rebuild_, *this);
        if (icon_picker_.handle_submit()) {
            return true;
        }

        for (auto& widget : widgets_) {
            if (auto* input = dynamic_cast<InputBoxSettingsWidget*>(widget.get())) {
                if (input->focused() && input->handle_submit()) {
                    return true;
                }
            }
        }
        return false;
    }

    void SettingsWindow::draw(int screen_w, int screen_h) const {
        draw_settings_window(
            screen_w,
            screen_h,
            SettingsWindowRenderView{
                visible_,
                bounds_,
                nav_width_,
                active_page_,
                max_scroll_y_,
                content_pane_rect_,
                scrollbar_track_rect_,
                scrollbar_thumb_rect_,
                scrollbar_drag_,
                nav_hover_.hovered_index(),
                row_hover_.hovered_index(),
                &nav_items_,
                &rows_,
                &widgets_,
                &dropdowns_,
                &rect_shader_,
                font_atlas_.get(),
                border_thickness_,
                panel_bg_,
                border_color_,
                sidebar_bg_,
                content_bg_,
                nav_hover_bg_,
                nav_active_bg_,
                row_bg_,
                row_hover_bg_,
                accent_color_,
                text_color_,
                value_color_,
                fullscreen(),
                hovered_control_action_,
                control_bar_style_,
            }
        );

        if (visible_ && icon_picker_.is_open()) {
            icon_picker_.draw(
                screen_w,
                screen_h,
                rect_shader_,
                font_atlas_.get(),
                accent_color_,
                border_color_,
                row_bg_,
                row_hover_bg_,
                nav_active_bg_,
                text_color_,
                value_color_
            );
        }
    }
} // namespace nao::shell