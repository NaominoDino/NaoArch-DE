#include "shell/layout.hpp"

#include <algorithm>

namespace nao::shell {
    namespace {

    std::vector<nao::model::AppSlot> build_app_slots(
        int screen_w,
        int bar_y,
        int bar_h,
        const nao::model::BarMetricsConfig& metrics,
        const std::vector<nao::model::AppConfigItem>& apps
    ) {
        std::vector<nao::model::AppSlot> slots;
        const int count = static_cast<int>(apps.size());
        if (count <= 0 || bar_h <= 0) {
            return slots;
        }

        const int size = std::clamp(metrics.icon_size, 1, bar_h);
        const int gap = std::max(0, metrics.spacing);
        const int total_w = count * size + (count - 1) * gap;
        const int start_x = (screen_w - total_w) / 2;
        const int y = bar_y + (bar_h - size) / 2;

        slots.reserve(apps.size());
        for (int i = 0; i < count; ++i) {
            const int x = start_x + i * (size + gap);
            slots.push_back(nao::model::AppSlot{
                apps[i].id,
                apps[i].label,
                apps[i].exec,
                nao::model::Rect{x, y, size, size}
            });
        }
        return slots;
    }

    } // namespace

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
            layout.app_slots = build_app_slots(screen_w, layout.bottom_bar.y, h, metrics, apps);
        }

        return layout;
    }
} // namespace nao::shell