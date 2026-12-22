// src/compositor/widgets/input_box.cpp
#include "compositor/widgets/input_box.hpp"

#include <algorithm>
#include <cstddef>
#include <string>

namespace nao::shell {
namespace {

std::string elide_text_to_width(
    const std::string& text,
    float max_width,
    const nao::render::FontAtlas* font_atlas
) {
    if (text.empty() || font_atlas == nullptr || !font_atlas->valid() || max_width <= 0.0f) {
        return {};
    }
    if (font_atlas->measure_text_width(text) <= max_width) {
        return text;
    }

    constexpr const char* kEllipsis = "...";
    const float ellipsis_w = font_atlas->measure_text_width(kEllipsis);
    if (ellipsis_w >= max_width) {
        return kEllipsis;
    }

    std::size_t len = text.size();
    while (len > 0) {
        std::string candidate = text.substr(0, len) + kEllipsis;
        if (font_atlas->measure_text_width(candidate) <= max_width) {
            return candidate;
        }
        --len;
    }
    return kEllipsis;
}

} // namespace

InputBox::InputBox(std::string id, nao::model::Rect bounds, std::string value)
    : id_(std::move(id)),
      bounds_(bounds),
      value_(std::move(value)),
      cursor_pos_(value_.size()) {}

void InputBox::set_value(std::string value) {
    value_ = std::move(value);
    cursor_pos_ = std::min(cursor_pos_, value_.size());
}

void InputBox::set_focused(bool focused) noexcept {
    focused_ = focused;
    if (!focused_) {
        hovered_ = false;
    }
}

bool InputBox::contains(double px, double py) const noexcept {
    return px >= bounds_.x && px <= bounds_.x + bounds_.w &&
           py >= bounds_.y && py <= bounds_.y + bounds_.h;
}

bool InputBox::handle_pointer_move(double px, double py) noexcept {
    hovered_ = contains(px, py);
    return hovered_;
}

bool InputBox::handle_pointer_press(double px, double py) noexcept {
    const bool hit = contains(px, py);
    focused_ = hit;
    if (hit) {
        cursor_pos_ = value_.size();
    }
    return hit;
}

bool InputBox::handle_char(uint32_t codepoint) {
    if (!focused_ || codepoint < 0x20 || codepoint == 0x7F) {
        return false;
    }
    if (codepoint <= 0x7F) {
        value_.insert(value_.begin() + static_cast<std::ptrdiff_t>(cursor_pos_), static_cast<char>(codepoint));
        ++cursor_pos_;
        notify_changed();
        return true;
    }
    return false;
}

bool InputBox::handle_backspace() {
    if (!focused_ || cursor_pos_ == 0 || value_.empty()) {
        return false;
    }
    value_.erase(cursor_pos_ - 1, 1);
    --cursor_pos_;
    notify_changed();
    return true;
}

bool InputBox::handle_delete() {
    if (!focused_ || cursor_pos_ >= value_.size()) {
        return false;
    }
    value_.erase(cursor_pos_, 1);
    notify_changed();
    return true;
}

bool InputBox::handle_move_cursor(int delta) noexcept {
    if (!focused_) {
        return false;
    }
    if (delta < 0) {
        const std::size_t step = static_cast<std::size_t>(-delta);
        cursor_pos_ = (step >= cursor_pos_) ? 0 : cursor_pos_ - step;
    } else if (delta > 0) {
        cursor_pos_ = std::min(value_.size(), cursor_pos_ + static_cast<std::size_t>(delta));
    }
    return true;
}

bool InputBox::handle_submit() {
    if (!focused_) {
        return false;
    }
    if (on_submit_) {
        on_submit_(value_);
    }
    return true;
}

void InputBox::notify_changed() {
    if (on_change_) {
        on_change_(value_);
    }
}

void InputBox::draw(
    int screen_w,
    int screen_h,
    const SettingsWindowShader& shader,
    const nao::render::FontAtlas* font_atlas
) const {
    if (bounds_.w <= 0 || bounds_.h <= 0 || !shader.valid()) {
        return;
    }

    const RgbaColor border_color = focused_
        ? RgbaColor{0.36f, 0.62f, 0.98f, 0.95f}
        : (hovered_ ? RgbaColor{0.28f, 0.34f, 0.44f, 0.95f} : RgbaColor{0.20f, 0.24f, 0.32f, 0.95f});

    shader.draw_rect(screen_w, screen_h, bounds_.x, bounds_.y, bounds_.w, bounds_.h, border_color);

    const nao::model::Rect inner{
        bounds_.x + 1,
        bounds_.y + 1,
        std::max(1, bounds_.w - 2),
        std::max(1, bounds_.h - 2)
    };
    shader.draw_rect(screen_w, screen_h, inner.x, inner.y, inner.w, inner.h, RgbaColor{0.08f, 0.10f, 0.14f, 0.98f});

    if (font_atlas != nullptr && font_atlas->valid()) {
        constexpr float kPadX = 8.0f;
        const float max_text_w = std::max(0.0f, static_cast<float>(inner.w) - kPadX * 2.0f);

        const std::string full_text = value_.empty()
            ? (prefix_ + placeholder_)
            : (prefix_ + value_);
        const std::string display_text = elide_text_to_width(full_text, max_text_w, font_atlas);

        const float font_h = static_cast<float>(font_atlas->pixel_height());
        const float text_y = static_cast<float>(inner.y) +
                             (static_cast<float>(inner.h) - font_h) * 0.5f;
        const float text_x = static_cast<float>(inner.x) + kPadX;

        const RgbaColor text_color = value_.empty()
            ? RgbaColor{0.48f, 0.52f, 0.58f, 1.0f}
            : RgbaColor{0.92f, 0.94f, 0.97f, 1.0f};
        font_atlas->draw_text(screen_w, screen_h, display_text, text_x, text_y, text_color);

        if (focused_) {
            const std::string before_cursor = prefix_ + value_.substr(0, cursor_pos_);
            const float raw_caret_x = text_x + font_atlas->measure_text_width(before_cursor);
            const float max_caret_x = static_cast<float>(inner.x + inner.w) - kPadX;
            const float caret_x = std::min(raw_caret_x, max_caret_x);

            const int caret_h = std::max(8, std::min(inner.h - 8, static_cast<int>(font_h)));
            const int caret_y = inner.y + (inner.h - caret_h) / 2;
            shader.draw_rect(
                screen_w,
                screen_h,
                static_cast<int>(caret_x),
                caret_y,
                2,
                caret_h,
                RgbaColor{0.95f, 0.97f, 1.0f, 0.95f}
            );
        }
    }
}

} // namespace nao::shell