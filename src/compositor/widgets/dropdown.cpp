#include "compositor/widgets/dropdown.hpp"

#include <algorithm>

namespace nao::shell {
    namespace {
    constexpr int kScrollbarWidth = 8;
    constexpr int kScrollbarPad = 2;
    } // namespace

    DropdownOption::DropdownOption(
        std::string key,
        std::string label,
        std::vector<std::string> options,
        int selected_index,
        nao::model::Rect bounds,
        ValueChangedCallback on_changed,
        std::shared_ptr<nao::render::FontAtlas> font_atlas
    )
        : key_(std::move(key)),
        label_(std::move(label)),
        options_(std::move(options)),
        bounds_(bounds),
        on_changed_(std::move(on_changed)),
        font_atlas_(std::move(font_atlas)) {
        set_selected_index(selected_index);
    }

    std::string DropdownOption::selected_value() const {
        if (options_.empty()) {
            return {};
        }
        const int idx = std::clamp(selected_index_, 0, static_cast<int>(options_.size()) - 1);
        return options_[static_cast<size_t>(idx)];
    }

    void DropdownOption::set_selected_index(int index) noexcept {
        if (options_.empty()) {
            selected_index_ = 0;
            scroll_offset_ = 0;
            return;
        }
        selected_index_ = std::clamp(index, 0, static_cast<int>(options_.size()) - 1);
        const int vis = visible_item_count();
        if (selected_index_ < scroll_offset_) {
            scroll_offset_ = selected_index_;
        } else if (selected_index_ >= scroll_offset_ + vis) {
            scroll_offset_ = selected_index_ - vis + 1;
        }
        clamp_scroll();
    }

    void DropdownOption::set_options(std::vector<std::string> options, int selected_index) {
        options_ = std::move(options);
        scroll_offset_ = 0;
        set_selected_index(selected_index);
        close();
    }

    void DropdownOption::set_max_visible_items(int count) noexcept {
        max_visible_items_ = std::max(1, count);
        clamp_scroll();
    }

    int DropdownOption::item_height() const noexcept {
        return std::max(32, bounds_.h - 8);
    }

    int DropdownOption::visible_item_count() const noexcept {
        const int total = static_cast<int>(options_.size());
        if (total <= 0) {
            return 0;
        }
        return std::min(total, std::max(1, max_visible_items_));
    }

    int DropdownOption::max_scroll_offset() const noexcept {
        const int total = static_cast<int>(options_.size());
        const int vis = visible_item_count();
        return std::max(0, total - vis);
    }

    void DropdownOption::clamp_scroll() noexcept {
        scroll_offset_ = std::clamp(scroll_offset_, 0, max_scroll_offset());
    }

    nao::model::Rect DropdownOption::popup_rect() const noexcept {
        const int ih = item_height();
        const int vis = visible_item_count();
        const int total_h = ih * vis;
        const int pop_w = std::max(150, bounds_.w / 2);
        const int pop_x = bounds_.x + bounds_.w - pop_w;
        const int pop_y = bounds_.y + bounds_.h + 4;
        return nao::model::Rect{pop_x, pop_y, pop_w, total_h};
    }

    nao::model::Rect DropdownOption::scrollbar_track_rect() const noexcept {
        const nao::model::Rect pop = popup_rect();
        return nao::model::Rect{
            pop.x + pop.w - kScrollbarWidth - kScrollbarPad,
            pop.y + kScrollbarPad,
            kScrollbarWidth,
            std::max(8, pop.h - kScrollbarPad * 2)
        };
    }

    nao::model::Rect DropdownOption::scrollbar_thumb_rect() const noexcept {
        const nao::model::Rect track = scrollbar_track_rect();
        const int total = static_cast<int>(options_.size());
        const int vis = visible_item_count();
        if (total <= vis || vis <= 0) {
            return track;
        }

        const int thumb_h = std::max(
            16,
            (track.h * vis) / total
        );
        const int max_thumb_travel = std::max(0, track.h - thumb_h);
        const int max_scroll = max_scroll_offset();
        const int thumb_y = (max_scroll > 0)
            ? track.y + (max_thumb_travel * scroll_offset_) / max_scroll
            : track.y;

        return nao::model::Rect{track.x, thumb_y, track.w, thumb_h};
    }

    void DropdownOption::set_scroll_from_pointer_y(double py) noexcept {
        const nao::model::Rect track = scrollbar_track_rect();
        const nao::model::Rect thumb = scrollbar_thumb_rect();
        const int max_thumb_travel = std::max(1, track.h - thumb.h);
        const double rel = std::clamp(
            (py - static_cast<double>(track.y) - static_cast<double>(thumb.h) * 0.5) /
                static_cast<double>(max_thumb_travel),
            0.0,
            1.0
        );
        scroll_offset_ = static_cast<int>(rel * static_cast<double>(max_scroll_offset()) + 0.5);
        clamp_scroll();
    }

    bool DropdownOption::contains_popup(double px, double py) const noexcept {
        if (!open_ || options_.empty()) {
            return false;
        }
        return popup_rect().contains(px, py);
    }

    bool DropdownOption::handle_pointer_move(double px, double py) noexcept {
        hovered_ = bounds_.contains(px, py);
        hovered_option_index_ = -1;

        if (!open_ || options_.empty()) {
            dragging_scrollbar_ = false;
            return hovered_;
        }

        if (dragging_scrollbar_) {
            set_scroll_from_pointer_y(py);
            return true;
        }

        const nao::model::Rect pop = popup_rect();
        if (pop.contains(px, py)) {
            const bool has_bar = max_scroll_offset() > 0;
            const int list_right = has_bar
                ? (pop.x + pop.w - kScrollbarWidth - kScrollbarPad * 2)
                : (pop.x + pop.w);

            if (px < static_cast<double>(list_right)) {
                const int ih = item_height();
                const int row = static_cast<int>((py - static_cast<double>(pop.y)) / static_cast<double>(ih));
                const int idx = scroll_offset_ + row;
                if (row >= 0 && row < visible_item_count() && idx >= 0 && idx < static_cast<int>(options_.size())) {
                    hovered_option_index_ = idx;
                }
            }
            return true;
        }

        return hovered_;
    }

    bool DropdownOption::handle_pointer_press(double px, double py) {
        if (open_ && !options_.empty()) {
            const nao::model::Rect pop = popup_rect();
            if (pop.contains(px, py)) {
                const bool has_bar = max_scroll_offset() > 0;
                if (has_bar) {
                    const nao::model::Rect track = scrollbar_track_rect();
                    const nao::model::Rect thumb = scrollbar_thumb_rect();
                    if (thumb.contains(px, py)) {
                        dragging_scrollbar_ = true;
                        return true;
                    }
                    if (track.contains(px, py)) {
                        set_scroll_from_pointer_y(py);
                        dragging_scrollbar_ = true;
                        return true;
                    }
                }

                const int list_right = has_bar
                    ? (pop.x + pop.w - kScrollbarWidth - kScrollbarPad * 2)
                    : (pop.x + pop.w);
                if (px < static_cast<double>(list_right)) {
                    const int ih = item_height();
                    const int row = static_cast<int>((py - static_cast<double>(pop.y)) / static_cast<double>(ih));
                    const int idx = scroll_offset_ + row;
                    if (row >= 0 && row < visible_item_count() && idx >= 0 && idx < static_cast<int>(options_.size())) {
                        const bool changed = (idx != selected_index_);
                        selected_index_ = idx;
                        open_ = false;
                        hovered_option_index_ = -1;
                        dragging_scrollbar_ = false;
                        if (changed && on_changed_) {
                            on_changed_(selected_index_, selected_value());
                        }
                    }
                }
                return true;
            }
        }

        if (bounds_.contains(px, py)) {
            open_ = !open_;
            if (!open_) {
                hovered_option_index_ = -1;
                dragging_scrollbar_ = false;
            } else {
                set_selected_index(selected_index_);
            }
            return true;
        }

        if (open_) {
            open_ = false;
            hovered_option_index_ = -1;
            dragging_scrollbar_ = false;
        }
        return false;
    }

    bool DropdownOption::handle_pointer_wheel(double delta_y) noexcept {
        if (!open_ || options_.empty() || max_scroll_offset() <= 0) {
            return false;
        }
        const int step = (delta_y > 0.0) ? -1 : ((delta_y < 0.0) ? 1 : 0);
        if (step == 0) {
            return true;
        }
        scroll_offset_ += step;
        clamp_scroll();
        return true;
    }

    void DropdownOption::handle_pointer_release() noexcept {
        dragging_scrollbar_ = false;
    }

    void DropdownOption::draw_base(
        int screen_w,
        int screen_h,
        const SettingsWindowShader& rect_shader
    ) const {
        if (bounds_.w <= 0 || bounds_.h <= 0 || !rect_shader.valid()) {
            return;
        }

        rect_shader.draw_rect(
            screen_w,
            screen_h,
            bounds_.x,
            bounds_.y,
            bounds_.w,
            bounds_.h,
            (hovered_ || open_) ? hover_color_ : bg_color_
        );

        if (font_atlas_ && font_atlas_->valid()) {
            const float fh = static_cast<float>(font_atlas_->pixel_height());
            const float ty = static_cast<float>(bounds_.y) + (static_cast<float>(bounds_.h) - fh) * 0.5f;

            font_atlas_->draw_text(
                screen_w,
                screen_h,
                label_,
                static_cast<float>(bounds_.x + 14),
                ty,
                text_color_
            );

            const std::string display_val = selected_value() + (open_ ? " ^" : " ⌄");
            const float val_w = font_atlas_->measure_text_width(display_val);
            const float vx = static_cast<float>(bounds_.x + bounds_.w - 14) - val_w;
            font_atlas_->draw_text(screen_w, screen_h, display_val, vx, ty, value_color_);
        }
    }

    void DropdownOption::draw_popup(
        int screen_w,
        int screen_h,
        const SettingsWindowShader& rect_shader
    ) const {
        if (!open_ || options_.empty() || !rect_shader.valid()) {
            return;
        }

        const nao::model::Rect pop = popup_rect();
        const int ih = item_height();
        const int vis = visible_item_count();
        const bool has_bar = max_scroll_offset() > 0;
        const int text_area_w = has_bar
            ? std::max(20, pop.w - kScrollbarWidth - kScrollbarPad * 3 - 12)
            : std::max(20, pop.w - 20);

        rect_shader.draw_rect(screen_w, screen_h, pop.x, pop.y, pop.w, pop.h, popup_bg_);

        for (int row = 0; row < vis; ++row) {
            const int idx = scroll_offset_ + row;
            if (idx < 0 || idx >= static_cast<int>(options_.size())) {
                break;
            }

            const int iy = pop.y + row * ih;
            const bool is_hovered = (idx == hovered_option_index_);
            const bool is_selected = (idx == selected_index_);

            if (is_hovered) {
                const int row_w = has_bar
                    ? std::max(1, pop.w - kScrollbarWidth - kScrollbarPad * 2)
                    : pop.w;
                rect_shader.draw_rect(screen_w, screen_h, pop.x, iy, row_w, ih, popup_hover_);
            }

            if (font_atlas_ && font_atlas_->valid()) {
                const float fh = static_cast<float>(font_atlas_->pixel_height());
                const float ty = static_cast<float>(iy) + (static_cast<float>(ih) - fh) * 0.5f;
                font_atlas_->draw_text(
                    screen_w,
                    screen_h,
                    options_[static_cast<size_t>(idx)],
                    static_cast<float>(pop.x + 12),
                    ty,
                    (is_selected || is_hovered) ? value_color_ : text_color_
                );
            }
        }

        if (has_bar) {
            const nao::model::Rect track = scrollbar_track_rect();
            const nao::model::Rect thumb = scrollbar_thumb_rect();
            rect_shader.draw_rect(screen_w, screen_h, track.x, track.y, track.w, track.h, track_color_);
            rect_shader.draw_rect(screen_w, screen_h, thumb.x, thumb.y, thumb.w, thumb.h, thumb_color_);
        }

        const int b = 1;
        rect_shader.draw_rect(screen_w, screen_h, pop.x, pop.y, pop.w, b, border_color_);
        rect_shader.draw_rect(screen_w, screen_h, pop.x, pop.y + pop.h - b, pop.w, b, border_color_);
        rect_shader.draw_rect(screen_w, screen_h, pop.x, pop.y, b, pop.h, border_color_);
        rect_shader.draw_rect(screen_w, screen_h, pop.x + pop.w - b, pop.y, b, pop.h, border_color_);
        (void)text_area_w;
    }

    void DropdownOption::draw(
        int screen_w,
        int screen_h,
        const SettingsWindowShader& rect_shader
    ) const {
        draw_base(screen_w, screen_h, rect_shader);
        draw_popup(screen_w, screen_h, rect_shader);
    }
} // namespace nao::shell