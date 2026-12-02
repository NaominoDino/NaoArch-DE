#include "compositor/views/settings_window.hpp"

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

    int hover_style_index(HoverStyle h) noexcept {
        switch (h) {
            case HoverStyle::Pill: return 0;
            case HoverStyle::Outline: return 1;
            case HoverStyle::Corners: return 2;
        }
        return 0;
    }

    HoverStyle hover_style_from_index(int idx) noexcept {
        switch (idx) {
            case 1: return HoverStyle::Outline;
            case 2: return HoverStyle::Corners;
            case 0:
            default: return HoverStyle::Pill;
        }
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
            hovered_row_index_ = -1;
            active_slider_index_ = -1;
            rebuild_layout();
        }
    }

    bool SettingsWindow::has_open_dropdown() const noexcept {
        for (const auto& dd : dropdowns_) {
            if (dd.is_open()) {
                return true;
            }
        }
        return false;
    }

    bool SettingsWindow::contains_any_open_popup(double px, double py) const noexcept {
        for (const auto& dd : dropdowns_) {
            if (dd.contains_popup(px, py)) {
                return true;
            }
        }
        return false;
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
        dropdowns_.clear();
        sliders_.clear();
        active_slider_index_ = -1;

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
            dropdowns_.emplace_back(
                std::move(key),
                std::move(label),
                std::move(options),
                selected_index,
                nao::model::Rect{pane_x, row_y, pane_w, kRowH},
                std::move(on_changed),
                font_atlas_
            );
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
            sliders_.emplace_back(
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
            );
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
                    hover_style_index(bar_cfg_.hover_style),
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

                std::vector<std::string> res_options;
                int selected_res = 0;
                for (const auto& m : display_state_.available_modes) {
                    const std::string label = std::to_string(m.width) + "x" + std::to_string(m.height);
                    if (std::find(res_options.begin(), res_options.end(), label) == res_options.end()) {
                        if (m.width == display_state_.width && m.height == display_state_.height) {
                            selected_res = static_cast<int>(res_options.size());
                        }
                        res_options.push_back(label);
                    }
                }
                if (res_options.empty()) {
                    res_options.push_back(
                        std::to_string(display_state_.width) + "x" + std::to_string(display_state_.height)
                    );
                }

                std::vector<std::string> hz_options;
                int selected_hz = 0;
                for (const auto& m : display_state_.available_modes) {
                    if (m.width == display_state_.width && m.height == display_state_.height) {
                        const std::string hz_label = std::to_string(m.refresh_hz) + " Hz";
                        if (std::find(hz_options.begin(), hz_options.end(), hz_label) == hz_options.end()) {
                            if (m.refresh_hz == display_state_.refresh_hz) {
                                selected_hz = static_cast<int>(hz_options.size());
                            }
                            hz_options.push_back(hz_label);
                        }
                    }
                }
                if (hz_options.empty()) {
                    hz_options.push_back(std::to_string(display_state_.refresh_hz) + " Hz");
                }

                add_dropdown(
                    "display.resolution",
                    "Resolution",
                    std::move(res_options),
                    selected_res,
                    [this, notify_display_changed](int, const std::string& val) {
                        const auto x_pos = val.find('x');
                        if (x_pos == std::string::npos) {
                            return;
                        }
                        const uint32_t w = static_cast<uint32_t>(std::strtoul(val.substr(0, x_pos).c_str(), nullptr, 10));
                        const uint32_t h = static_cast<uint32_t>(std::strtoul(val.substr(x_pos + 1).c_str(), nullptr, 10));
                        if (w == 0 || h == 0) {
                            return;
                        }

                        display_state_.width = w;
                        display_state_.height = h;

                        bool hz_supported = false;
                        uint32_t first_hz = display_state_.refresh_hz;
                        bool found_mode = false;
                        for (const auto& m : display_state_.available_modes) {
                            if (m.width == w && m.height == h) {
                                if (!found_mode) {
                                    first_hz = m.refresh_hz;
                                    found_mode = true;
                                }
                                if (m.refresh_hz == display_state_.refresh_hz) {
                                    hz_supported = true;
                                    break;
                                }
                            }
                        }
                        if (!hz_supported && found_mode) {
                            display_state_.refresh_hz = first_hz;
                        }

                        rebuild_layout();
                        notify_display_changed();
                    }
                );

                add_dropdown(
                    "display.refresh_rate",
                    "Refresh Rate",
                    std::move(hz_options),
                    selected_hz,
                    [this, notify_display_changed](int, const std::string& val) {
                        const uint32_t hz = static_cast<uint32_t>(std::strtoul(val.c_str(), nullptr, 10));
                        if (hz > 0 && hz != display_state_.refresh_hz) {
                            display_state_.refresh_hz = hz;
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
        if (active_slider_index_ >= 0 &&
            active_slider_index_ < static_cast<int>(sliders_.size())) {
            sliders_[static_cast<size_t>(active_slider_index_)].handle_pointer_move(px, py);
            return true;
        }

        for (auto& dd : dropdowns_) {
            if (dd.is_dragging_scrollbar()) {
                dd.handle_pointer_move(px, py);
                return true;
            }
        }

        const bool in_win = contains(px, py);
        const bool in_popup = contains_any_open_popup(px, py);

        if (!in_win && !in_popup) {
            hovered_nav_index_ = -1;
            hovered_row_index_ = -1;
            for (auto& dd : dropdowns_) {
                dd.handle_pointer_move(px, py);
            }
            for (auto& slider : sliders_) {
                slider.handle_pointer_move(px, py);
            }
            return false;
        }

        hovered_nav_index_ = -1;
        hovered_row_index_ = -1;

        if (in_win && !in_popup) {
            for (size_t i = 0; i < nav_items_.size(); ++i) {
                if (nav_items_[i].rect.contains(px, py)) {
                    hovered_nav_index_ = static_cast<int>(i);
                    break;
                }
            }

            for (size_t i = 0; i < rows_.size(); ++i) {
                if (rows_[i].rect.contains(px, py)) {
                    hovered_row_index_ = static_cast<int>(i);
                    break;
                }
            }
        }

        for (auto& dd : dropdowns_) {
            dd.handle_pointer_move(px, py);
        }

        if (in_win && !in_popup) {
            for (auto& slider : sliders_) {
                slider.handle_pointer_move(px, py);
            }
        }

        return true;
    }

    bool SettingsWindow::handle_pointer_press(double px, double py) {
        const bool in_win = contains(px, py);
        const bool in_popup = contains_any_open_popup(px, py);

        if (!in_win && !in_popup) {
            for (auto& dd : dropdowns_) {
                dd.close();
            }
            return false;
        }

        if (in_popup) {
            for (auto& dd : dropdowns_) {
                if (dd.contains_popup(px, py) && dd.handle_pointer_press(px, py)) {
                    for (auto& other : dropdowns_) {
                        if (&other != &dd) {
                            other.close();
                        }
                    }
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

        for (auto& dd : dropdowns_) {
            if (dd.handle_pointer_press(px, py)) {
                for (auto& other : dropdowns_) {
                    if (&other != &dd) {
                        other.close();
                    }
                }
                return true;
            }
        }

        for (const auto& row : rows_) {
            if (row.rect.contains(px, py)) {
                activate_setting_row(row.key);
                return true;
            }
        }

        for (size_t i = 0; i < sliders_.size(); ++i) {
            if (sliders_[i].handle_pointer_press(px, py)) {
                active_slider_index_ = static_cast<int>(i);
                return true;
            }
        }

        return true;
    }

    bool SettingsWindow::handle_pointer_wheel(double delta_y) noexcept {
        for (auto& dd : dropdowns_) {
            if (dd.is_open() && dd.handle_pointer_wheel(delta_y)) {
                return true;
            }
        }
        return false;
    }

    void SettingsWindow::handle_pointer_release() noexcept {
        for (auto& dd : dropdowns_) {
            dd.handle_pointer_release();
        }
        for (auto& slider : sliders_) {
            slider.handle_pointer_release();
        }
        active_slider_index_ = -1;
    }

    void SettingsWindow::draw(int screen_w, int screen_h) const {
        if (!visible_ || bounds_.w <= 0 || bounds_.h <= 0 || !rect_shader_.valid()) {
            return;
        }

        glDisable(GL_DEPTH_TEST);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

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
            const bool is_hovered = (static_cast<int>(i) == hovered_nav_index_);

            if (is_active) {
                draw_rect(nav.rect.x, nav.rect.y, nav.rect.w, nav.rect.h, nav_active_bg_);
                draw_rect(nav.rect.x, nav.rect.y + 6, 4, nav.rect.h - 12, accent_color_);
            } else if (is_hovered) {
                draw_rect(nav.rect.x, nav.rect.y, nav.rect.w, nav.rect.h, nav_hover_bg_);
            }
        }

        for (size_t i = 0; i < rows_.size(); ++i) {
            const auto& row = rows_[i];
            const bool is_hovered = (static_cast<int>(i) == hovered_row_index_);
            draw_rect(
                row.rect.x,
                row.rect.y,
                row.rect.w,
                row.rect.h,
                is_hovered ? row_hover_bg_ : row_bg_
            );
        }

        for (const auto& dd : dropdowns_) {
            dd.draw_base(screen_w, screen_h, rect_shader_);
        }

        for (const auto& slider : sliders_) {
            slider.draw(screen_w, screen_h, rect_shader_);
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

        for (const auto& dd : dropdowns_) {
            dd.draw_popup(screen_w, screen_h, rect_shader_);
        }

        const int b = std::max(1, border_thickness_);
        draw_rect(bounds_.x, bounds_.y, bounds_.w, b, border_color_);
        draw_rect(bounds_.x, bounds_.y + bounds_.h - b, bounds_.w, b, border_color_);
        draw_rect(bounds_.x, bounds_.y, b, bounds_.h, border_color_);
        draw_rect(bounds_.x + bounds_.w - b, bounds_.y, b, bounds_.h, border_color_);
    }
} // namespace nao::shell