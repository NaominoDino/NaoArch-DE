#include "compositor/widgets/settings.hpp"

#include <algorithm>

namespace nao::shell {
    SettingsWidget::SettingsWidget(
        std::string key,
        std::string label,
        nao::model::Rect bounds,
        std::shared_ptr<nao::render::FontAtlas> font_atlas
    )
        : key_(std::move(key)),
          label_(std::move(label)),
          bounds_(bounds),
          font_atlas_(std::move(font_atlas)) {}

    void SettingsWidget::draw_row_container(
        int screen_w,
        int screen_h,
        const SettingsWindowShader& rect_shader,
        bool highlighted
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
            highlighted ? hover_color_ : bg_color_
        );
    }

    void SettingsWidget::draw_label_text(
        int screen_w,
        int screen_h,
        float right_limit_x
    ) const {
        if (!font_atlas_ || !font_atlas_->valid() || bounds_.w <= 0 || bounds_.h <= 0) {
            return;
        }

        const float fh = static_cast<float>(font_atlas_->pixel_height());
        const float ty = static_cast<float>(bounds_.y) + (static_cast<float>(bounds_.h) - fh) * 0.5f;
        const float lx = static_cast<float>(bounds_.x + 14);
        const float max_right = (right_limit_x > lx)
            ? right_limit_x
            : static_cast<float>(bounds_.x + bounds_.w - 14);

        std::string shown = label_;
        if (font_atlas_->measure_text_width(shown) > (max_right - lx) && shown.size() > 3) {
            while (shown.size() > 3 && font_atlas_->measure_text_width(shown + "...") > (max_right - lx)) {
                shown.pop_back();
            }
            shown += "...";
        }

        font_atlas_->draw_text(
            screen_w,
            screen_h,
            shown,
            lx,
            ty,
            text_color_
        );
    }
} // namespace nao::shell