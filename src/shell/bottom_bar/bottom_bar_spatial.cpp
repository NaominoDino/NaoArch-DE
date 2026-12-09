// shell/bottom_bar/bottom_bar_spatial.cpp
#include "shell/bottom_bar/bottom_bar_spatial.hpp"

#include <algorithm>

namespace nao::shell {
    nao::model::Rect compute_spatial_bar_rect(
        const nao::model::Rect& bottom_bar,
        const std::vector<nao::model::AppSlot>& app_slots,
        const BottomBarConfig& config
    ) noexcept {
        if (bottom_bar.empty() || app_slots.empty()) {
            return nao::model::Rect{};
        }

        int min_x = app_slots.front().rect.x;
        int max_x = app_slots.front().rect.x + app_slots.front().rect.w;
        int min_y = app_slots.front().rect.y;
        int max_y = app_slots.front().rect.y + app_slots.front().rect.h;

        for (const auto& slot : app_slots) {
            if (slot.rect.w <= 0 || slot.rect.h <= 0) {
                continue;
            }
            min_x = std::min(min_x, slot.rect.x);
            max_x = std::max(max_x, slot.rect.x + slot.rect.w);
            min_y = std::min(min_y, slot.rect.y);
            max_y = std::max(max_y, slot.rect.y + slot.rect.h);
        }

        // Include hover padding and half of slot spacing on outer edges so changing
        // spacing dynamically expands/contracts the spatial background region.
        const int spacing_pad = std::max(0, config.spacing) / 2;
        const int h_pad = std::max(4, config.hover_padding + spacing_pad);
        const int v_pad = std::max(4, config.hover_padding + 2);

        const int x0 = std::max(bottom_bar.x, min_x - h_pad);
        const int x1 = std::min(bottom_bar.x + bottom_bar.w, max_x + h_pad);
        const int y0 = std::max(bottom_bar.y, min_y - v_pad);
        const int y1 = std::min(bottom_bar.y + bottom_bar.h, max_y + v_pad);

        if (x1 <= x0 || y1 <= y0) {
            return nao::model::Rect{};
        }

        return nao::model::Rect{x0, y0, x1 - x0, y1 - y0};
    }
} // namespace nao::shell