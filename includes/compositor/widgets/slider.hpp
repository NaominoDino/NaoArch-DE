#pragma once

#include "compositor/widgets/settings.hpp"
#include "interface/i_settings_widget.hpp"

#include <functional>

namespace nao::shell {
    class SliderControl final : public ISliderControl, public SettingsWidget {
    public:
        using ValueChangedCallback = ISliderControl::ValueChangedCallback;

        SliderControl(
            std::string key,
            std::string label,
            int min_value,
            int max_value,
            int value,
            int step,
            std::string unit,
            nao::model::Rect bounds,
            ValueChangedCallback on_changed = {},
            std::shared_ptr<nao::render::FontAtlas> font_atlas = {}
        );

        int value() const noexcept override { return value_; }
        bool dragging() const noexcept override { return dragging_; }
        bool is_capturing_pointer() const noexcept override { return dragging_; }

        void set_value(int value) noexcept override;
        void set_dragging(bool dragging) noexcept override { dragging_ = dragging; }

        bool handle_pointer_move(double px, double py) noexcept override;
        bool handle_pointer_press(double px, double py) override;
        void handle_pointer_release() noexcept override { dragging_ = false; }

        void draw(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& rect_shader
        ) const override;

    private:
        int value_from_x(double px) const noexcept;
        nao::model::Rect track_rect() const noexcept;

        int min_value_ = 0;
        int max_value_ = 100;
        int value_ = 0;
        int step_ = 1;
        std::string unit_;
        ValueChangedCallback on_changed_;

        bool dragging_ = false;

        RgbaColor track_bg_{0.08f, 0.11f, 0.16f, 0.95f};
        RgbaColor track_fill_{0.48f, 0.76f, 1.00f, 0.98f};
        RgbaColor thumb_color_{0.92f, 0.95f, 0.98f, 1.00f};
        RgbaColor slider_value_color_{0.68f, 0.80f, 0.94f, 1.00f};
    };
} // namespace nao::shell