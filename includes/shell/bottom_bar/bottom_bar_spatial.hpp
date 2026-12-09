// shell/bottom_bar/bottom_bar_spatial.hpp
#pragma once

#include "model/shell_layout.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"

#include <vector>

namespace nao::shell {
    // Computes the dynamic background rectangle around app slots (including spacing/padding).
    // Returns an empty rect if there are no slots or if bottom_bar is empty.
    nao::model::Rect compute_spatial_bar_rect(
        const nao::model::Rect& bottom_bar,
        const std::vector<nao::model::AppSlot>& app_slots,
        const BottomBarConfig& config
    ) noexcept;
} // namespace nao::shell