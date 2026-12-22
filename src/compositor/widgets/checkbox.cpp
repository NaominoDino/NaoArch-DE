#include "compositor/widgets/checkbox.hpp"

#include <algorithm>
#include <iostream>

namespace nao::shell {

Checkbox::Checkbox(
    std::string id,
    nao::model::Rect box_bounds,
    std::string label,
    bool checked
)
    : id_(std::move(id)),
      box_bounds_(box_bounds),
      label_(std::move(label)),
      checked_(checked) {}

bool Checkbox::contains(double px, double py) const noexcept {
    const int label_w = label_.empty() ? 0 : static_cast<int>(label_.size()) * 9 + 12;
    const int hit_w = box_bounds_.w + label_w;
    return px >= box_bounds_.x && px <= box_bounds_.x + hit_w &&
           py >= box_bounds_.y && py <= box_bounds_.y + box_bounds_.h;
}

bool Checkbox::handle_pointer_move(double px, double py) noexcept {
    hovered_ = contains(px, py);
    return hovered_;
}

bool Checkbox::handle_pointer_press(double px, double py) {
    if (!contains(px, py)) {
        return false;
    }
    checked_ = !checked_;

    return true;
}

void Checkbox::draw(
    int screen_w,
    int screen_h,
    const SettingsWindowShader& shader,
    const nao::render::FontAtlas* font_atlas
) const {
    if (box_bounds_.w <= 0 || box_bounds_.h <= 0 || !shader.valid()) {
        return;
    }

    const RgbaColor frame_color = hovered_
        ? RgbaColor{0.55f, 0.72f, 0.96f, 0.95f}
        : RgbaColor{0.35f, 0.42f, 0.54f, 0.95f};
    shader.draw_rect(screen_w, screen_h, box_bounds_.x, box_bounds_.y, box_bounds_.w, box_bounds_.h, frame_color);

    const nao::model::Rect inner{
        box_bounds_.x + 2,
        box_bounds_.y + 2,
        std::max(1, box_bounds_.w - 4),
        std::max(1, box_bounds_.h - 4)
    };
    if (checked_) {
        shader.draw_rect(screen_w, screen_h, inner.x, inner.y, inner.w, inner.h, RgbaColor{0.22f, 0.58f, 0.96f, 1.0f});
        const nao::model::Rect mark{
            inner.x + std::max(2, inner.w / 4),
            inner.y + std::max(2, inner.h / 4),
            std::max(2, inner.w / 2),
            std::max(2, inner.h / 2)
        };
        shader.draw_rect(screen_w, screen_h, mark.x, mark.y, mark.w, mark.h, RgbaColor{0.98f, 0.99f, 1.0f, 1.0f});
    } else {
        shader.draw_rect(screen_w, screen_h, inner.x, inner.y, inner.w, inner.h, RgbaColor{0.10f, 0.12f, 0.16f, 0.95f});
    }

    if (!label_.empty() && font_atlas != nullptr && font_atlas->valid()) {
        const float tx = static_cast<float>(box_bounds_.x + box_bounds_.w + 8);
        const float font_h = static_cast<float>(font_atlas->pixel_height());
        const float ty = static_cast<float>(box_bounds_.y) +
                         (static_cast<float>(box_bounds_.h) - font_h) * 0.5f;
        font_atlas->draw_text(screen_w, screen_h, label_, tx, ty, RgbaColor{0.90f, 0.92f, 0.96f, 1.0f});
    }
}

} // namespace nao::shell