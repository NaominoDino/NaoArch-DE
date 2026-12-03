#pragma once

#include "compositor/hover.hpp"
#include "compositor/views/settings_window_shader.hpp"
#include "compositor/widgets/dropdown.hpp"
#include "compositor/widgets/settings.hpp"
#include "compositor/widgets/slider.hpp"
#include "compositor/window.hpp"
#include "interface/i_display.hpp"
#include "render/font_atlas.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nao::shell {
    enum class SettingsPage {
        General,
        BottomBar,
        Display,
        Input
    };

    struct SettingItem {
        std::string key;
        std::string label;
        std::string value_text;
    };

    struct DisplaySettingsState {
        uint32_t width = 1920;
        uint32_t height = 1080;
        uint32_t refresh_hz = 60;
        std::vector<nao::interface::DisplayMode> available_modes;
    };

    class SettingsWindow final : public Window {
    public:
        using BottomBarChangedCallback = std::function<void(const BottomBarConfig&)>;
        using DisplayChangedCallback = std::function<void(const DisplaySettingsState&)>;

        SettingsWindow(
            nao::model::Rect bounds,
            BottomBarConfig bottom_bar_config,
            BottomBarChangedCallback on_bottom_bar_changed = {},
            std::shared_ptr<nao::render::FontAtlas> font_atlas = {},
            DisplaySettingsState display_state = {},
            DisplayChangedCallback on_display_changed = {}
        );
        ~SettingsWindow() override;

        SettingsWindow(const SettingsWindow&) = delete;
        SettingsWindow& operator=(const SettingsWindow&) = delete;
        SettingsWindow(SettingsWindow&&) = delete;
        SettingsWindow& operator=(SettingsWindow&&) = delete;

        void set_font_atlas(std::shared_ptr<nao::render::FontAtlas> font_atlas) noexcept {
            font_atlas_ = std::move(font_atlas);
        }

        void set_bottom_bar_config(const BottomBarConfig& cfg);
        const BottomBarConfig& bottom_bar_config() const noexcept { return bar_cfg_; }

        void set_display_state(DisplaySettingsState state);
        const DisplaySettingsState& display_state() const noexcept { return display_state_; }
        void set_on_display_changed(DisplayChangedCallback cb) {
            on_display_changed_ = std::move(cb);
        }

        void set_active_page(SettingsPage page) noexcept;
        SettingsPage active_page() const noexcept { return active_page_; }

        bool has_open_dropdown() const noexcept;
        bool contains_any_open_popup(double px, double py) const noexcept;

        bool handle_pointer_move(double px, double py) override;
        bool handle_pointer_press(double px, double py) override;
        bool handle_pointer_wheel(double delta_y) noexcept;
        void handle_pointer_release() noexcept;
        void draw(int screen_w, int screen_h) const override;

    private:
        struct NavEntry {
            SettingsPage page;
            std::string label;
            nao::model::Rect rect{};
        };

        struct RowEntry {
            std::string key;
            std::string label;
            std::string value;
            nao::model::Rect rect{};
        };

        void rebuild_layout();
        void activate_setting_row(const std::string& key);
        void close_other_dropdowns(const DropdownOption* keep_open) noexcept;

        BottomBarConfig bar_cfg_;
        BottomBarChangedCallback on_bottom_bar_changed_;
        std::shared_ptr<nao::render::FontAtlas> font_atlas_;
        DisplaySettingsState display_state_;
        DisplayChangedCallback on_display_changed_;

        SettingsPage active_page_ = SettingsPage::BottomBar;
        int nav_width_ = 210;
        int nav_item_height_ = 44;
        HoverTracker nav_hover_;
        HoverTracker row_hover_;
        SettingsWidget* capturing_widget_ = nullptr;

        SettingsWindowShader rect_shader_;

        std::vector<NavEntry> nav_items_;
        std::vector<RowEntry> rows_;
        std::vector<std::unique_ptr<SettingsWidget>> widgets_;
        std::vector<DropdownOption*> dropdowns_;

        RgbaColor sidebar_bg_{0.06f, 0.08f, 0.12f, 0.98f};
        RgbaColor content_bg_{0.10f, 0.13f, 0.18f, 0.98f};
        RgbaColor nav_hover_bg_{0.16f, 0.22f, 0.32f, 0.90f};
        RgbaColor nav_active_bg_{0.19f, 0.27f, 0.40f, 0.95f};
        RgbaColor row_bg_{0.14f, 0.18f, 0.25f, 0.90f};
        RgbaColor row_hover_bg_{0.20f, 0.27f, 0.38f, 0.95f};
        RgbaColor accent_color_{0.48f, 0.76f, 1.00f, 0.98f};
        RgbaColor text_color_{0.92f, 0.95f, 0.98f, 1.00f};
        RgbaColor value_color_{0.68f, 0.80f, 0.94f, 1.00f};
    };
} // namespace nao::shell