#include "compositor/views/settings_window.hpp"
#include "render/gl_program.hpp"

#include <GLES2/gl2.h>
#include <algorithm>
#include <cstdlib>

namespace nao::shell {
    namespace {

    int shape_index(SlotShape s) noexcept {
        return s == SlotShape::Circle ? 1 : 0;
    }

    SlotShape shape_from_index(int idx) noexcept {
        return idx == 1 ? SlotShape::Circle : SlotShape::Box;
    }

    struct OptionList {
        std::vector<std::string> items;
        int selected_index = 0;
    };

    OptionList collect_resolution_options(const DisplaySettingsState& state) {
        OptionList out;
        for (const auto& m : state.available_modes) {
            const std::string label = std::to_string(m.width) + "x" + std::to_string(m.height);
            if (std::find(out.items.begin(), out.items.end(), label) == out.items.end()) {
                if (m.width == state.width && m.height == state.height) {
                    out.selected_index = static_cast<int>(out.items.size());
                }
                out.items.push_back(label);
            }
        }
        if (out.items.empty()) {
            out.items.push_back(std::to_string(state.width) + "x" + std::to_string(state.height));
        }
        return out;
    }

    OptionList collect_refresh_options(const DisplaySettingsState& state) {
        OptionList out;
        for (const auto& m : state.available_modes) {
            if (m.width == state.width && m.height == state.height) {
                const std::string label = std::to_string(m.refresh_hz) + " Hz";
                if (std::find(out.items.begin(), out.items.end(), label) == out.items.end()) {
                    if (m.refresh_hz == state.refresh_hz) {
                        out.selected_index = static_cast<int>(out.items.size());
                    }
                    out.items.push_back(label);
                }
            }
        }
        if (out.items.empty()) {
            out.items.push_back(std::to_string(state.refresh_hz) + " Hz");
        }
        return out;
    }

    bool apply_resolution_selection(DisplaySettingsState& state, const std::string& val) noexcept {
        const auto x_pos = val.find('x');
        if (x_pos == std::string::npos) {
            return false;
        }
        const uint32_t w = static_cast<uint32_t>(std::strtoul(val.substr(0, x_pos).c_str(), nullptr, 10));
        const uint32_t h = static_cast<uint32_t>(std::strtoul(val.substr(x_pos + 1).c_str(), nullptr, 10));
        if (w == 0 || h == 0) {
            return false;
        }

        state.width = w;
        state.height = h;

        bool hz_supported = false;
        uint32_t first_hz = state.refresh_hz;
        bool found_mode = false;
        for (const auto& m : state.available_modes) {
            if (m.width == w && m.height == h) {
                if (!found_mode) {
                    first_hz = m.refresh_hz;
                    found_mode = true;
                }
                if (m.refresh_hz == state.refresh_hz) {
                    hz_supported = true;
                    break;
                }
            }
        }
        if (!hz_supported && found_mode) {
            state.refresh_hz = first_hz;
        }
        return true;
    }

    } // namespace

    SettingsWindow::SettingsWindow(
        nao::model::Rect bounds,
        BottomBarConfig bottom_bar_config,
        BottomBarChangedCallback on_bottom_bar_changed,
        std::shared_ptr<nao::render::FontAtlas> font_atlas,
        DisplaySettingsState display_state,
        DisplayChangedCallback on_display_changed
    )
        : Window("settings", "Settings", bounds),
        bar_cfg_(bottom_bar_config),
        on_bottom_bar_changed_(std::move(on_bottom_bar_changed)),
        font_atlas_(std::move(font_atlas)),
        display_state_(std::move(display_state)),
        on_display_changed_(std::move(on_display_changed)) {
        rebuild_layout();
    }

    SettingsWindow::~SettingsWindow() = default;

    void SettingsWindow::set_bottom_bar_config(const BottomBarConfig& cfg) {
        bar_cfg_ = cfg;
        rebuild_layout();
    }

    void SettingsWindow::set_display_state(DisplaySettingsState state) {
        display_state_ = std::move(state);
        rebuild_layout();
    }

    void SettingsWindow::set_active_page(SettingsPage page) noexcept {
        if (active_page_ != page) {
            active_page_ = page;
            row_hover_.clear();
            capturing_widget_ = nullptr;
            rebuild_layout();
        }
    }

    bool SettingsWindow::has_open_dropdown() const noexcept {
        for (const auto* dd : dropdowns_) {
            if (dd != nullptr && dd->is_open()) {
                return true;
            }
        }
        return false;
    }

    bool SettingsWindow::contains_any_open_popup(double px, double py) const noexcept {
        for (const auto* dd : dropdowns_) {
            if (dd != nullptr && dd->contains_popup(px, py)) {
                return true;
            }
        }
        return false;
    }

    void SettingsWindow::close_other_dropdowns(const DropdownOption* keep_open) noexcept {
        for (auto* dd : dropdowns_) {
            if (dd != nullptr && dd != keep_open) {
                dd->close();
            }
        }
    }

    void SettingsWindow::rebuild_layout() {
        nav_items_ = {
            {SettingsPage::General, "General", {}},
            {SettingsPage::BottomBar, "Bottom Bar", {}},
            {SettingsPage::Display, "Display", {}},
            {SettingsPage::Input, "Input", {}},
        };

        const int left_x = bounds_.x + 12;
        int cur_y = bounds_.y + 16;
        const int item_w = std::max(80, nav_width_ - 24);

        for (auto& nav : nav_items_) {
            nav.rect = nao::model::Rect{left_x, cur_y, item_w, nav_item_height_};
            cur_y += nav_item_height_ + 8;
        }

        rows_.clear();
        widgets_.clear();
        dropdowns_.clear();
        capturing_widget_ = nullptr;

        const int pane_x = bounds_.x + nav_width_ + 20;
        const int pane_w = std::max(120, bounds_.w - nav_width_ - 40);
        int row_y = bounds_.y + 20;
        constexpr int kRowH = 48;
        constexpr int kRowGap = 10;

        auto add_row = [&](std::string key, std::string label, std::string value) {
            rows_.push_back(RowEntry{
                std::move(key),
                std::move(label),
                std::move(value),
                nao::model::Rect{pane_x, row_y, pane_w, kRowH}
            });
            row_y += kRowH + kRowGap;
        };

        auto add_dropdown = [&](
            std::string key,
            std::string label,
            std::vector<std::string> options,
            int selected_index,
            DropdownOption::ValueChangedCallback on_changed
        ) {
            auto dd = std::make_unique<DropdownOption>(
                std::move(key),
                std::move(label),
                std::move(options),
                selected_index,
                nao::model::Rect{pane_x, row_y, pane_w, kRowH},
                std::move(on_changed),
                font_atlas_
            );
            dropdowns_.push_back(dd.get());
            widgets_.push_back(std::move(dd));
            row_y += kRowH + kRowGap;
        };

        auto add_slider = [&](
            std::string key,
            std::string label,
            int min_val,
            int max_val,
            int cur_val,
            int step,
            std::string unit,
            SliderControl::ValueChangedCallback on_changed
        ) {
            widgets_.push_back(std::make_unique<SliderControl>(
                std::move(key),
                std::move(label),
                min_val,
                max_val,
                cur_val,
                step,
                std::move(unit),
                nao::model::Rect{pane_x, row_y, pane_w, kRowH},
                std::move(on_changed),
                font_atlas_
            ));
            row_y += kRowH + kRowGap;
        };

        auto notify_bar_changed = [&]() {
            if (on_bottom_bar_changed_) {
                on_bottom_bar_changed_(bar_cfg_);
            }
        };

        auto notify_display_changed = [&]() {
            if (on_display_changed_) {
                on_display_changed_(display_state_);
            }
        };

        switch (active_page_) {
            case SettingsPage::BottomBar:
                add_row("bar.enabled", "Enabled", bar_cfg_.enabled ? "true" : "false");
                add_dropdown(
                    "style.shape",
                    "Slot Shape",
                    {"box", "circle"},
                    shape_index(bar_cfg_.shape),
                    [this, notify_bar_changed](int idx, const std::string&) {
                        bar_cfg_.shape = shape_from_index(idx);
                        notify_bar_changed();
                    }
                );
                add_dropdown(
                    "style.hover_style",
                    "Hover Style",
                    {"pill", "outline", "corners"},
                    hover_style_to_index(bar_cfg_.hover_style),
                    [this, notify_bar_changed](int idx, const std::string&) {
                        bar_cfg_.hover_style = hover_style_from_index(idx);
                        notify_bar_changed();
                    }
                );
                add_slider(
                    "bar.height",
                    "Bar Height",
                    48,
                    84,
                    bar_cfg_.height,
                    4,
                    " px",
                    [this, notify_bar_changed](int val) {
                        bar_cfg_.height = val;
                        notify_bar_changed();
                    }
                );
                add_slider(
                    "bar.icon_size",
                    "Icon Size",
                    28,
                    52,
                    bar_cfg_.icon_size,
                    4,
                    " px",
                    [this, notify_bar_changed](int val) {
                        bar_cfg_.icon_size = val;
                        notify_bar_changed();
                    }
                );
                add_slider(
                    "bar.spacing",
                    "Slot Spacing",
                    8,
                    28,
                    bar_cfg_.spacing,
                    2,
                    " px",
                    [this, notify_bar_changed](int val) {
                        bar_cfg_.spacing = val;
                        notify_bar_changed();
                    }
                );
                break;
            case SettingsPage::General:
                add_row("general.session", "Session Backend", "DRM/KMS + GLES2");
                add_row("general.config_dir", "Config Source", "config/");
                break;
            case SettingsPage::Display: {
                add_row("display.mode", "Output Mode", "Native CRTC");
                add_row("display.vsync", "Vsync / Present", "DRM Page Flip");

                const OptionList res = collect_resolution_options(display_state_);
                add_dropdown(
                    "display.resolution",
                    "Resolution",
                    res.items,
                    res.selected_index,
                    [this, notify_display_changed](int, const std::string& val) {
                        if (!apply_resolution_selection(display_state_, val)) {
                            return;
                        }
                        rebuild_layout();
                        notify_display_changed();
                    }
                );

                const OptionList hz = collect_refresh_options(display_state_);
                add_dropdown(
                    "display.refresh_rate",
                    "Refresh Rate",
                    hz.items,
                    hz.selected_index,
                    [this, notify_display_changed](int, const std::string& val) {
                        const uint32_t rate = static_cast<uint32_t>(std::strtoul(val.c_str(), nullptr, 10));
                        if (rate > 0 && rate != display_state_.refresh_hz) {
                            display_state_.refresh_hz = rate;
                            notify_display_changed();
                        }
                    }
                );
                break;
            }
            case SettingsPage::Input:
                add_row("input.seat", "Seat", "seat0 (libinput)");
                add_row("input.exit_key", "Exit Key", "Escape");
                break;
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
        if (capturing_widget_ != nullptr) {
            capturing_widget_->handle_pointer_move(px, py);
            return true;
        }

        const bool in_win = contains(px, py);
        const bool in_popup = contains_any_open_popup(px, py);

        nav_hover_.clear();
        row_hover_.clear();

        if (!in_win && !in_popup) {
            for (auto& widget : widgets_) {
                widget->handle_pointer_move(px, py);
            }
            return false;
        }

        if (in_win && !in_popup) {
            nav_hover_.update(nav_items_.data(), nav_items_.size(), px, py);
            row_hover_.update(rows_.data(), rows_.size(), px, py);
        }

        for (auto& widget : widgets_) {
            if (!in_win || in_popup) {
                if (dynamic_cast<DropdownOption*>(widget.get()) != nullptr) {
                    widget->handle_pointer_move(px, py);
                }
            } else {
                widget->handle_pointer_move(px, py);
            }
        }

        return true;
    }

    bool SettingsWindow::handle_pointer_press(double px, double py) {
        const bool in_win = contains(px, py);
        const bool in_popup = contains_any_open_popup(px, py);

        if (!in_win && !in_popup) {
            for (auto& widget : widgets_) {
                widget->close();
            }
            capturing_widget_ = nullptr;
            return false;
        }

        auto try_press_widget = [&](SettingsWidget& widget, bool popup_only) -> bool {
            if (popup_only && !widget.contains_popup(px, py)) {
                return false;
            }
            if (!widget.handle_pointer_press(px, py)) {
                return false;
            }
            close_other_dropdowns(dynamic_cast<DropdownOption*>(&widget));
            if (widget.is_capturing_pointer()) {
                capturing_widget_ = &widget;
            }
            return true;
        };

        if (in_popup) {
            for (auto& widget : widgets_) {
                if (try_press_widget(*widget, true)) {
                    return true;
                }
            }
        }

        for (const auto& nav : nav_items_) {
            if (nav.rect.contains(px, py)) {
                set_active_page(nav.page);
                return true;
            }
        }

        for (auto& widget : widgets_) {
            if (try_press_widget(*widget, false)) {
                return true;
            }
        }

        for (const auto& row : rows_) {
            if (row.rect.contains(px, py)) {
                activate_setting_row(row.key);
                return true;
            }
        }

        return true;
    }

    bool SettingsWindow::handle_pointer_wheel(double delta_y) noexcept {
        for (auto& widget : widgets_) {
            if (widget->is_open() && widget->handle_pointer_wheel(delta_y)) {
                return true;
            }
        }
        return false;
    }

    void SettingsWindow::handle_pointer_release() noexcept {
        for (auto& widget : widgets_) {
            widget->handle_pointer_release();
        }
        capturing_widget_ = nullptr;
    }

    void SettingsWindow::draw(int screen_w, int screen_h) const {
        if (!visible_ || bounds_.w <= 0 || bounds_.h <= 0 || !rect_shader_.valid()) {
            return;
        }

        nao::render::gl::set_2d_overlay_state(true);

        auto draw_rect = [&](int x, int y, int w, int h, const RgbaColor& c) {
            rect_shader_.draw_rect(screen_w, screen_h, x, y, w, h, c);
        };

        draw_rect(bounds_.x, bounds_.y, bounds_.w, bounds_.h, panel_bg_);
        draw_rect(bounds_.x, bounds_.y, nav_width_, bounds_.h, sidebar_bg_);
        draw_rect(
            bounds_.x + nav_width_,
            bounds_.y,
            std::max(0, bounds_.w - nav_width_),
            bounds_.h,
            content_bg_
        );

        for (size_t i = 0; i < nav_items_.size(); ++i) {
            const auto& nav = nav_items_[i];
            const bool is_active = (nav.page == active_page_);
            const bool is_hovered = (static_cast<int>(i) == nav_hover_.hovered_index());

            if (is_active) {
                draw_rect(nav.rect.x, nav.rect.y, nav.rect.w, nav.rect.h, nav_active_bg_);
                draw_rect(nav.rect.x, nav.rect.y + 6, 4, nav.rect.h - 12, accent_color_);
            } else if (is_hovered) {
                draw_rect(nav.rect.x, nav.rect.y, nav.rect.w, nav.rect.h, nav_hover_bg_);
            }
        }

        for (size_t i = 0; i < rows_.size(); ++i) {
            const auto& row = rows_[i];
            const bool is_hovered = (static_cast<int>(i) == row_hover_.hovered_index());
            draw_rect(
                row.rect.x,
                row.rect.y,
                row.rect.w,
                row.rect.h,
                is_hovered ? row_hover_bg_ : row_bg_
            );
        }

        for (const auto& widget : widgets_) {
            if (const auto* dd = dynamic_cast<const DropdownOption*>(widget.get())) {
                dd->draw_base(screen_w, screen_h, rect_shader_);
            } else {
                widget->draw(screen_w, screen_h, rect_shader_);
            }
        }

        if (font_atlas_ && font_atlas_->valid()) {
            const float fh = static_cast<float>(font_atlas_->pixel_height());

            for (size_t i = 0; i < nav_items_.size(); ++i) {
                const auto& nav = nav_items_[i];
                const bool is_active = (nav.page == active_page_);
                const float tx = static_cast<float>(nav.rect.x + 16);
                const float ty = static_cast<float>(nav.rect.y) + (static_cast<float>(nav.rect.h) - fh) * 0.5f;
                font_atlas_->draw_text(
                    screen_w,
                    screen_h,
                    nav.label,
                    tx,
                    ty,
                    is_active ? accent_color_ : text_color_
                );
            }

            for (const auto& row : rows_) {
                const float ty = static_cast<float>(row.rect.y) + (static_cast<float>(row.rect.h) - fh) * 0.5f;
                font_atlas_->draw_text(
                    screen_w,
                    screen_h,
                    row.label,
                    static_cast<float>(row.rect.x + 14),
                    ty,
                    text_color_
                );

                const float val_w = font_atlas_->measure_text_width(row.value);
                const float vx = static_cast<float>(row.rect.x + row.rect.w - 14) - val_w;
                font_atlas_->draw_text(screen_w, screen_h, row.value, vx, ty, value_color_);
            }
        }

        for (const auto* dd : dropdowns_) {
            if (dd != nullptr) {
                dd->draw_popup(screen_w, screen_h, rect_shader_);
            }
        }

        const int b = std::max(1, border_thickness_);
        draw_rect(bounds_.x, bounds_.y, bounds_.w, b, border_color_);
        draw_rect(bounds_.x, bounds_.y + bounds_.h - b, bounds_.w, b, border_color_);
        draw_rect(bounds_.x, bounds_.y, b, bounds_.h, border_color_);
        draw_rect(bounds_.x + bounds_.w - b, bounds_.y, b, bounds_.h, border_color_);
    }
} // namespace nao::shell