#pragma once

#include "compositor/views/settings_window_shader.hpp"
#include "model/shell_layout.hpp"
#include "render/font_atlas.hpp"

#include <functional>
#include <string>
#include <utility>

namespace nao::shell {
    class Checkbox {
    public:
        Checkbox() = default;
        Checkbox(
            std::string id,
            nao::model::Rect box_bounds,
            std::string label = {},
            bool checked = false
        );

        const std::string& id() const noexcept { return id_; }

        void set_bounds(const nao::model::Rect& bounds) noexcept { box_bounds_ = bounds; }
        const nao::model::Rect& bounds() const noexcept { return box_bounds_; }

        void set_label(std::string label) { label_ = std::move(label); }
        const std::string& label() const noexcept { return label_; }

        bool checked() const noexcept { return checked_; }
        void set_checked(bool checked) noexcept { checked_ = checked; }

        void set_on_toggle(std::function<void(bool)> cb) { on_toggle_ = std::move(cb); }

        bool contains(double px, double py) const noexcept;
        bool handle_pointer_move(double px, double py) noexcept;
        bool handle_pointer_press(double px, double py);

        void draw(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& shader,
            const nao::render::FontAtlas* font_atlas
        ) const;

    private:
        std::string id_;
        nao::model::Rect box_bounds_{};
        std::string label_;
        bool checked_ = false;
        bool hovered_ = false;
        std::function<void(bool)> on_toggle_;
    };
} // namespace nao::shell