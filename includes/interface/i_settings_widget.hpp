#pragma once

#include "model/shell_layout.hpp"

#include <functional>
#include <string>
#include <vector>

namespace nao::shell {
    class SettingsWindowShader;

    class ISettingsWidget {
    public:
        using AnyChangedCallback = std::function<void()>;

        virtual ~ISettingsWidget() = default;

        virtual const std::string& key() const noexcept = 0;
        virtual const std::string& label() const noexcept = 0;
        virtual const nao::model::Rect& bounds() const noexcept = 0;
        virtual void set_bounds(nao::model::Rect bounds) noexcept = 0;

        virtual void set_on_any_changed(AnyChangedCallback cb) = 0;

        virtual bool is_open() const noexcept { return false; }
        virtual void close() noexcept {}
        virtual bool contains_popup(double, double) const noexcept { return false; }
        virtual bool is_capturing_pointer() const noexcept { return false; }

        virtual bool handle_pointer_move(double px, double py) noexcept = 0;
        virtual bool handle_pointer_press(double px, double py) = 0;
        virtual bool handle_pointer_wheel(double) noexcept { return false; }
        virtual void handle_pointer_release() noexcept {}

        virtual void draw(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& rect_shader
        ) const = 0;
    };

    class ISliderControl : virtual public ISettingsWidget {
    public:
        using ValueChangedCallback = std::function<void(int value)>;

        ~ISliderControl() override = default;

        virtual int value() const noexcept = 0;
        virtual bool dragging() const noexcept = 0;
        virtual void set_value(int value) noexcept = 0;
        virtual void set_dragging(bool dragging) noexcept = 0;
    };

    class IDropdownOption : virtual public ISettingsWidget {
    public:
        using ValueChangedCallback = std::function<void(int index, const std::string& value)>;

        ~IDropdownOption() override = default;

        virtual int selected_index() const noexcept = 0;
        virtual std::string selected_value() const = 0;
        virtual bool is_dragging_scrollbar() const noexcept = 0;

        virtual void set_selected_index(int index) noexcept = 0;
        virtual void set_options(std::vector<std::string> options, int selected_index = 0) = 0;
        virtual void set_max_visible_items(int count) noexcept = 0;

        virtual void draw_base(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& rect_shader
        ) const = 0;

        virtual void draw_popup(
            int screen_w,
            int screen_h,
            const SettingsWindowShader& rect_shader
        ) const = 0;
    };
} // namespace nao::shell