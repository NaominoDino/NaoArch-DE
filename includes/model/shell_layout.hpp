#pragma once

#include <string>
#include <vector>

namespace nao::model {
    struct Rect {
        int x = 0;
        int y = 0;
        int w = 0;
        int h = 0;

        [[nodiscard]] constexpr bool empty() const noexcept {
            return w <= 0 || h <= 0;
        }

        [[nodiscard]] constexpr bool contains(double px, double py) const noexcept {
            return px >= static_cast<double>(x) &&
                px < static_cast<double>(x + w) &&
                py >= static_cast<double>(y) &&
                py < static_cast<double>(y + h);
        }
    };

    struct AppConfigItem {
        std::string id;
        std::string label;
        std::string icon;
        std::string exec;
        bool custom = true;
    };

    struct AppSlot {
        std::string id;
        std::string label;
        std::string exec;
        Rect rect;
    };

    struct ShellLayout {
        bool top_enabled = false;
        Rect top_bar;
        bool bottom_enabled = false;
        Rect bottom_bar;
        std::vector<AppSlot> app_slots;
    };

    struct BarMetricsConfig {
        bool top_enabled = true;
        int top_height = 36;
        bool bottom_enabled = true;
        int bottom_height = 60;
        int icon_size = 36;
        int spacing = 14;
    };
} // namespace nao::model