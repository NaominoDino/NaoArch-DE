#pragma once

#include "compositor/hover.hpp"
#include "compositor/views/settings/settings_common.hpp"
#include "compositor/views/settings_window_shader.hpp"
#include "compositor/window_control_bar.hpp"
#include "interface/i_settings_widget.hpp"
#include "model/shell_layout.hpp"
#include "render/font_atlas.hpp"

#include <memory>
#include <vector>

namespace nao::shell {
    struct SettingsWindowRenderView {
        bool visible = true;
        nao::model::Rect bounds{};
        int nav_width = 210;
        SettingsPage active_page = SettingsPage::BottomBar;
        int max_scroll_y = 0;

        nao::model::Rect content_pane_rect{};
        nao::model::Rect scrollbar_track_rect{};
        nao::model::Rect scrollbar_thumb_rect{};
        ScrollbarDragState scrollbar_drag{};

        int nav_hovered_index = -1;
        int row_hovered_index = -1;

        const std::vector<NavEntry>* nav_items = nullptr;
        const std::vector<RowEntry>* rows = nullptr;
        const std::vector<std::unique_ptr<ISettingsWidget>>* widgets = nullptr;
        const std::vector<IDropdownOption*>* dropdowns = nullptr;

        const SettingsWindowShader* rect_shader = nullptr;
        const nao::render::FontAtlas* font_atlas = nullptr;

        int border_thickness = 1;
        RgbaColor panel_bg{};
        RgbaColor border_color{};
        RgbaColor sidebar_bg{};
        RgbaColor content_bg{};
        RgbaColor nav_hover_bg{};
        RgbaColor nav_active_bg{};
        RgbaColor row_bg{};
        RgbaColor row_hover_bg{};
        RgbaColor accent_color{};
        RgbaColor text_color{};
        RgbaColor value_color{};

        bool fullscreen = false;
        WindowControlAction hovered_control_action = WindowControlAction::None;
        WindowControlBarStyle control_bar_style{};
    };

    void draw_settings_window(int screen_w, int screen_h, const SettingsWindowRenderView& view);
} // namespace nao::shell