// includes/app/shell_config.hpp
#pragma once

#include "compositor/views/settings_window.hpp"
#include "compositor/window_controller.hpp"
#include "interface/i_display.hpp"
#include "model/shell_layout.hpp"

#include <cstdint>
#include <string_view>
#include <vector>

namespace nao::app {
    uint32_t read_env_u32(const char* name, uint32_t fallback) noexcept;
    std::vector<nao::shell::DisplayModeInfo> collect_display_modes(
        const std::vector<nao::interface::DisplayMode>& modes
    );
    nao::model::Rect compute_settings_bounds(
        int screen_w,
        int screen_h,
        const nao::model::BarMetricsConfig& metrics
    ) noexcept;
    void sync_window_work_area(
        nao::shell::WindowController& window_controller,
        const nao::model::ShellLayout& layout,
        const nao::model::BarMetricsConfig& metrics
    ) noexcept;
    bool contains_case_insensitive(std::string_view haystack, std::string_view needle) noexcept;
    std::vector<nao::model::AppConfigItem> default_apps();
} // namespace nao::app