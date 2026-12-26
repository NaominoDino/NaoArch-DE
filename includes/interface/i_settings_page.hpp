#pragma once

#include "interface/i_display.hpp"
#include "interface/i_settings_widget.hpp"
#include "model/shell_layout.hpp"
#include "render/font_atlas.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"
#include "shell/top_bar.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nao::shell {
    enum class SettingsPage {
        General,
        TopBar,
        BottomBar,
        Display,
        Input,
        Apps,
    };

    enum class RenderTargetBackend {
        X11,
        DrmKms,
    };

    struct DisplaySettingsState {
        uint32_t width = 1920;
        uint32_t height = 1080;
        uint32_t refresh_hz = 60;
        std::vector<nao::interface::DisplayMode> available_modes;
        RenderTargetBackend render_target = RenderTargetBackend::X11;
    };

    using DisplayModeInfo = nao::interface::DisplayMode;

    struct AppEntryConfig {
        std::string id;
        std::string label;
        std::string exec;
        std::string icon;
        bool execution = true;
    };

    struct RowEntry;

    struct PageBuildContext {
        nao::model::Rect pane_rect{};
        int row_height = 48;
        int row_gap = 10;
        std::shared_ptr<nao::render::FontAtlas> font_atlas;

        std::vector<RowEntry>& rows;
        std::vector<std::unique_ptr<ISettingsWidget>>& widgets;
        std::vector<IDropdownOption*>& dropdowns;

        TopBarConfig& top_bar_cfg;
        std::function<void()> notify_top_bar_changed;

        BottomBarConfig& bar_cfg;
        std::function<void()> notify_bar_changed;

        DisplaySettingsState& display_state;
        std::function<void()> notify_display_changed;

        std::vector<AppEntryConfig>& app_entries;
        std::function<void()> notify_apps_changed;

        std::function<void(const std::string& app_id, nao::model::Rect anchor)> open_icon_picker;

        std::function<void()> rebuild_layout;
    };

    class ISettingsPageBuilder {
    public:
        virtual ~ISettingsPageBuilder() = default;
        virtual SettingsPage page() const noexcept = 0;
        virtual void build(PageBuildContext& ctx, int& io_raw_y) const = 0;
    };

    void append_setting_row(
        PageBuildContext& ctx,
        int& io_raw_y,
        std::string key,
        std::string label,
        std::string value
    );

    void append_setting_dropdown(
        PageBuildContext& ctx,
        int& io_raw_y,
        std::string key,
        std::string label,
        std::vector<std::string> options,
        int selected_index,
        IDropdownOption::ValueChangedCallback on_changed
    );

    void append_setting_slider(
        PageBuildContext& ctx,
        int& io_raw_y,
        std::string key,
        std::string label,
        int min_val,
        int max_val,
        int cur_val,
        int step,
        std::string unit,
        ISliderControl::ValueChangedCallback on_changed
    );
} // namespace nao::shell