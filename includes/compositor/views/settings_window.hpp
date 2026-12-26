#pragma once

#include "compositor/hover.hpp"
#include "compositor/views/settings/settings_common.hpp"
#include "compositor/views/settings_window_shader.hpp"
#include "compositor/widgets/icon_picker.hpp"
#include "compositor/window.hpp"
#include "interface/i_display_page.hpp"
#include "interface/i_settings_page.hpp"
#include "interface/i_settings_widget.hpp"
#include "interface/i_top_bar_page.hpp"
#include "render/font_atlas.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"
#include "shell/top_bar.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nao::shell {
    struct PageBuildContext;

    class SettingsWindow final : public Window {
    public:
        using TopBarChangedCallback = std::function<void(const TopBarConfig&)>;
        using BottomBarChangedCallback = std::function<void(const BottomBarConfig&)>;
        using DisplayChangedCallback = std::function<void(const DisplaySettingsState&)>;
        using AppEntriesChangedCallback = std::function<void(const std::vector<AppEntryConfig>&)>;

        SettingsWindow(
            nao::model::Rect bounds,
            BottomBarConfig bottom_bar_config,
            BottomBarChangedCallback on_bottom_bar_changed = {},
            std::shared_ptr<nao::render::FontAtlas> font_atlas = {},
            DisplaySettingsState display_state = {},
            DisplayChangedCallback on_display_changed = {},
            TopBarConfig top_bar_config = {},
            TopBarChangedCallback on_top_bar_changed = {},
            std::vector<AppEntryConfig> app_entries = {},
            AppEntriesChangedCallback on_app_entries_changed = {}
        );
        ~SettingsWindow() override;

        SettingsWindow(const SettingsWindow&) = delete;
        SettingsWindow& operator=(const SettingsWindow&) = delete;
        SettingsWindow(SettingsWindow&&) = delete;
        SettingsWindow& operator=(SettingsWindow&&) = delete;

        void set_font_atlas(std::shared_ptr<nao::render::FontAtlas> font_atlas) noexcept {
            font_atlas_ = std::move(font_atlas);
        }

        void set_top_bar_config(const TopBarConfig& cfg);
        const TopBarConfig& top_bar_config() const noexcept { return top_bar_cfg_; }
        void set_on_top_bar_changed(TopBarChangedCallback cb) {
            on_top_bar_changed_ = std::move(cb);
        }

        void set_bottom_bar_config(const BottomBarConfig& cfg);
        const BottomBarConfig& bottom_bar_config() const noexcept { return bar_cfg_; }

        void set_display_state(DisplaySettingsState state);
        const DisplaySettingsState& display_state() const noexcept { return display_state_; }
        void set_on_display_changed(DisplayChangedCallback cb) {
            on_display_changed_ = std::move(cb);
        }

        void set_app_entries(std::vector<AppEntryConfig> entries);
        const std::vector<AppEntryConfig>& app_entries() const noexcept { return app_entries_; }
        void set_on_app_entries_changed(AppEntriesChangedCallback cb) {
            on_app_entries_changed_ = std::move(cb);
        }

        void set_bottom_bar_submenu_open(bool open) noexcept;
        bool bottom_bar_submenu_open() const noexcept { return bottom_bar_submenu_open_; }
        void open_apps_page() noexcept;

        void set_active_page(SettingsPage page) noexcept;
        SettingsPage active_page() const noexcept { return active_page_; }
        void scroll_by(int dy) noexcept;
        void set_scroll_y(int y) noexcept;
        int scroll_y() const noexcept { return scroll_y_; }
        int max_scroll_y() const noexcept { return max_scroll_y_; }

        bool has_open_dropdown() const noexcept;
        bool contains_any_open_popup(double px, double py) const noexcept;

        bool handle_pointer_move(double px, double py) override;
        bool handle_pointer_press(double px, double py) override;
        bool handle_pointer_wheel(double delta_y) noexcept override;
        void handle_pointer_release() noexcept;

        bool handle_char(uint32_t codepoint);
        bool handle_backspace();
        bool handle_delete();
        bool handle_move_cursor(int delta);
        bool handle_submit();

        void draw(int screen_w, int screen_h) const override;
        void rebuild_layout();

    private:
        bool handling_pointer_ = false;
        bool pending_rebuild_ = false;
        bool bottom_bar_submenu_open_ = false;

        IconPickerWidget icon_picker_;

        void register_default_pages();
        const ISettingsPageBuilder* find_page_builder(SettingsPage page) const noexcept;
        void schedule_or_rebuild();
        void open_icon_picker_popup(const std::string& app_id, nao::model::Rect anchor);
        PageBuildContext make_page_context(const nao::model::Rect& pane, int row_h, int row_gap);
        void activate_setting_row(const std::string& key);
        void close_other_dropdowns(const IDropdownOption* keep_open) noexcept;
        void clear_other_input_focus(const ISettingsWidget* keep_focused) noexcept;

        TopBarConfig top_bar_cfg_;
        TopBarChangedCallback on_top_bar_changed_;
        BottomBarConfig bar_cfg_;
        BottomBarChangedCallback on_bottom_bar_changed_;
        std::shared_ptr<nao::render::FontAtlas> font_atlas_;
        DisplaySettingsState display_state_;
        DisplayChangedCallback on_display_changed_;
        std::vector<AppEntryConfig> app_entries_;
        AppEntriesChangedCallback on_app_entries_changed_;

        SettingsPage active_page_ = SettingsPage::BottomBar;
        int scroll_y_ = 0;
        int max_scroll_y_ = 0;
        nao::model::Rect content_pane_rect_{};
        nao::model::Rect scrollbar_track_rect_{};
        nao::model::Rect scrollbar_thumb_rect_{};
        ScrollbarDragState scrollbar_drag_{};

        int nav_width_ = 210;
        int nav_item_height_ = 44;
        HoverTracker nav_hover_;
        HoverTracker row_hover_;
        ISettingsWidget* capturing_widget_ = nullptr;

        SettingsWindowShader rect_shader_;

        std::vector<std::unique_ptr<ISettingsPageBuilder>> page_builders_;
        std::vector<NavEntry> nav_items_;
        std::vector<RowEntry> rows_;
        std::vector<std::unique_ptr<ISettingsWidget>> widgets_;
        std::vector<IDropdownOption*> dropdowns_;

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