#include "compositor/widgets/slider.hpp"
#include <algorithm>
#include <cmath>

namespace nao::shell {
    SliderControl::SliderControl(
        std::string key,
        std::string label,
        int min_value,
        int max_value,
        int value,
        int step,
        std::string unit,
        nao::model::Rect bounds,
        ValueChangedCallback on_changed,
        std::shared_ptr<nao::render::FontAtlas> font_atlas
    )
        : key_(std::move(key)),
        label_(std::move(label)),
        min_value_(min_value),
        max_value_(std::max(min_value, max_value)),
        step_(std::max(1, step)),
        unit_(std::move(unit)),
        bounds_(bounds),
        on_changed_(std::move(on_changed)),
        font_atlas_(std::move(font_atlas)) {
        set_value(value);
    }

    void SliderControl::set_value(int value) noexcept {
        const int clamped = std::clamp(value, min_value_, max_value_);
        const int offset = clamped - min_value_;
        const int snapped = min_value_ + ((offset + step_ / 2) / step_) * step_;
        value_ = std::clamp(snapped, min_value_, max_value_);
    }

    nao::model::Rect SliderControl::track_rect() const noexcept {
        const int track_w = std::max(60, bounds_.w / 4);
        const int track_h = 6;
        const int track_x = bounds_.x + bounds_.w - 14 - track_w;
        const int track_y = bounds_.y + (bounds_.h - track_h) / 2;
        return nao::model::Rect{track_x, track_y, track_w, track_h};
    }

    int SliderControl::value_from_x(double px) const noexcept {
        const nao::model::Rect tr = track_rect();
        if (max_value_ <= min_value_ || tr.w <= 0) {
            return min_value_;
        }

        const double ratio = std::clamp(
            (px - static_cast<double>(tr.x)) / static_cast<double>(tr.w),
            0.0,
            1.0
        );
        const double raw = static_cast<double>(min_value_) +
            ratio * static_cast<double>(max_value_ - min_value_);
        const int rounded = static_cast<int>(std::llround(raw));
        const int offset = rounded - min_value_;
        const int snapped = min_value_ + ((offset + step_ / 2) / step_) * step_;
        return std::clamp(snapped, min_value_, max_value_);
    }

    bool SliderControl::handle_pointer_move(double px, double py) noexcept {
        hovered_ = bounds_.contains(px, py);

        if (dragging_) {
            const int prev = value_;
            set_value(value_from_x(px));
            if (value_ != prev && on_changed_) {
                on_changed_(value_);
            }
            return true;
        }

        return hovered_;
    }

    bool SliderControl::handle_pointer_press(double px, double py) {
        if (!bounds_.contains(px, py)) {
            return false;
        }

        dragging_ = true;
        hovered_ = true;

        const int prev = value_;
        const nao::model::Rect tr = track_rect();
        if (px >= static_cast<double>(tr.x - 8) && px <= static_cast<double>(tr.x + tr.w + 8)) {
            set_value(value_from_x(px));
        } else {
            set_value(value_ + step_);
            if (value_ == prev && max_value_ > min_value_) {
                set_value(min_value_);
            }
        }

        if (value_ != prev && on_changed_) {
            on_changed_(value_);
        }
        return true;
    }

    void SliderControl::draw(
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
            (hovered_ || dragging_) ? hover_color_ : bg_color_
        );

        const nao::model::Rect tr = track_rect();
        rect_shader.draw_rect(screen_w, screen_h, tr.x, tr.y, tr.w, tr.h, track_bg_);

        const float ratio = (max_value_ > min_value_)
            ? static_cast<float>(value_ - min_value_) / static_cast<float>(max_value_ - min_value_)
            : 0.0f;
        const int fill_w = std::clamp(static_cast<int>(ratio * static_cast<float>(tr.w)), 0, tr.w);
        if (fill_w > 0) {
            rect_shader.draw_rect(screen_w, screen_h, tr.x, tr.y, fill_w, tr.h, track_fill_);
        }

        const int thumb_w = 10;
        const int thumb_h = 18;
        const int thumb_x = std::clamp(
            tr.x + fill_w - thumb_w / 2,
            tr.x,
            tr.x + std::max(0, tr.w - thumb_w)
        );
        const int thumb_y = bounds_.y + (bounds_.h - thumb_h) / 2;
        rect_shader.draw_rect(screen_w, screen_h, thumb_x, thumb_y, thumb_w, thumb_h, thumb_color_);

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

            const std::string val_str = std::to_string(value_) + unit_;
            const float val_w = font_atlas_->measure_text_width(val_str);
            const float vx = static_cast<float>(tr.x - 12) - val_w;
            font_atlas_->draw_text(screen_w, screen_h, val_str, vx, ty, value_color_);
        }
    }
} // namespace nao::shell