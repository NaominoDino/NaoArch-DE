#pragma once

#include "compositor/widgets/dropdown.hpp"
#include "compositor/widgets/settings.hpp"
#include "compositor/widgets/slider.hpp"
#include "interface/i_display.hpp"
#include "interface/i_settings_page.hpp"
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
    struct SettingItem {
        std::string key;
        std::string label;
        std::string value_text;
    };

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

    struct ScrollbarGeometry {
        nao::model::Rect content_pane{};
        nao::model::Rect track{};
        nao::model::Rect thumb{};
        int max_scroll_y = 0;
    };

    struct ScrollbarDragState {
        bool active = false;
        double start_py = 0.0;
        int start_scroll_y = 0;
    };

    ScrollbarGeometry compute_scrollbar_geometry(
        const nao::model::Rect& window_bounds,
        int nav_width,
        int total_content_height,
        int scroll_y
    ) noexcept;

    ScrollbarDragState begin_scrollbar_drag(
        double py,
        int current_scroll_y,
        int max_scroll_y,
        const nao::model::Rect& track,
        const nao::model::Rect& thumb,
        int& out_next_scroll_y
    ) noexcept;

    int compute_scrollbar_drag_scroll(
        double py,
        const ScrollbarDragState& drag,
        int max_scroll_y,
        const nao::model::Rect& track,
        const nao::model::Rect& thumb
    ) noexcept;

    bool rect_overlaps_vertical_pane(const nao::model::Rect& item, const nao::model::Rect& pane) noexcept;
} // namespace nao::shell