#pragma once

#include "model/shell_layout.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"

#include <string>

namespace nao::shell {
    class Window {
    public:
        Window(std::string id, std::string title, nao::model::Rect bounds);
        virtual ~Window() = default;

        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;
        Window(Window&&) = default;
        Window& operator=(Window&&) = default;

        const std::string& id() const noexcept { return id_; }
        const std::string& title() const noexcept { return title_; }

        void set_bounds(const nao::model::Rect& bounds) noexcept { bounds_ = bounds; }
        const nao::model::Rect& bounds() const noexcept { return bounds_; }

        void set_visible(bool visible) noexcept { visible_ = visible; }
        bool visible() const noexcept { return visible_; }

        void set_focused(bool focused) noexcept { focused_ = focused; }
        bool focused() const noexcept { return focused_; }

        bool contains(double px, double py) const noexcept;

        virtual bool handle_pointer_move(double px, double py);
        virtual bool handle_pointer_press(double px, double py);
        virtual bool handle_pointer_wheel(double delta_y) noexcept {
            (void)delta_y;
            return false;
        }

        virtual void draw(int screen_w, int screen_h) const = 0;

    protected:
        std::string id_;
        std::string title_;
        nao::model::Rect bounds_{};
        bool visible_ = false;
        bool focused_ = false;

        RgbaColor panel_bg_{0.09f, 0.11f, 0.16f, 0.96f};
        RgbaColor border_color_{0.26f, 0.36f, 0.52f, 0.95f};
        int border_thickness_ = 2;
    };
} // namespace nao::shell