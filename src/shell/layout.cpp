#include "shell/layout.hpp"

#include <algorithm>

namespace nao::shell {
    nao::model::ShellLayout StandardBarLayoutEngine::compute(
        int screen_w,
        int screen_h,
        const nao::model::BarMetricsConfig& metrics,
        const std::vector<nao::model::AppConfigItem>& apps
    ) const {
        nao::model::ShellLayout layout;
        if (screen_w <= 0 || screen_h <= 0) {
            return layout;
        }

        if (metrics.top_enabled) {
            layout.top_enabled = true;
            layout.top_bar = nao::model::Rect{
                0, 0, screen_w, std::clamp(metrics.top_height, 0, screen_h)
            };
        }

        if (metrics.bottom_enabled) {
            layout.bottom_enabled = true;
            const int h = std::clamp(metrics.bottom_height, 0, screen_h);
            layout.bottom_bar = nao::model::Rect{
                0, screen_h - h, screen_w, h
            };

            const int count = static_cast<int>(apps.size());
            if (count > 0 && h > 0) {
                const int size = std::clamp(metrics.icon_size, 1, h);
                const int gap = std::max(0, metrics.spacing);
                const int total_w = count * size + (count - 1) * gap;
                const int start_x = (screen_w - total_w) / 2;
                const int y = layout.bottom_bar.y + (h - size) / 2;

                layout.app_slots.reserve(apps.size());
                for (int i = 0; i < count; ++i) {
                    const int x = start_x + i * (size + gap);
                    layout.app_slots.push_back(nao::model::AppSlot{
                        apps[i].id,
                        apps[i].label,
                        apps[i].exec,
                        nao::model::Rect{x, y, size, size}
                    });
                }
            }
        }

        return layout;
    }
} // namespace nao::shell