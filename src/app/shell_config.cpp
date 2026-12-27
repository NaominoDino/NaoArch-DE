// src/app/shell_config.cpp
#include "app/shell_config.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace nao::app {
    uint32_t read_env_u32(const char* name, uint32_t fallback) noexcept {
        const char* raw = std::getenv(name);
        if (raw == nullptr || raw[0] == '\0') {
            return fallback;
        }
        char* end = nullptr;
        const unsigned long val = std::strtoul(raw, &end, 10);
        if (end == raw || *end != '\0' || val == 0) {
            return fallback;
        }
        return static_cast<uint32_t>(val);
    }

    std::vector<nao::shell::DisplayModeInfo> collect_display_modes(
        const std::vector<nao::interface::DisplayMode>& modes
    ) {
        std::vector<nao::shell::DisplayModeInfo> out;
        out.reserve(modes.size());
        for (const auto& m : modes) {
            out.push_back(nao::shell::DisplayModeInfo{m.width, m.height, m.refresh_hz});
        }
        return out;
    }

    nao::model::Rect compute_settings_bounds(
        int screen_w,
        int screen_h,
        const nao::model::BarMetricsConfig& metrics
    ) noexcept {
        const int top_h = metrics.top_enabled ? metrics.top_height : 0;
        const int bottom_h = metrics.bottom_enabled ? metrics.bottom_height : 0;
        const int win_w = std::min(720, std::max(320, screen_w - 80));
        const int win_h = std::min(460, std::max(240, screen_h - top_h - bottom_h - 60));
        return nao::model::Rect{(screen_w - win_w) / 2, top_h + 20, win_w, win_h};
    }

    void sync_window_work_area(
        nao::shell::WindowController& window_controller,
        const nao::model::ShellLayout& layout,
        const nao::model::BarMetricsConfig& metrics
    ) noexcept {
        const int top_reserve = metrics.top_enabled ? layout.top_bar.h : 0;
        const int bottom_reserve = metrics.bottom_enabled ? layout.bottom_bar.h : 0;
        window_controller.set_bar_reserves(top_reserve, bottom_reserve);
    }

    bool contains_case_insensitive(std::string_view haystack, std::string_view needle) noexcept {
        if (needle.empty() || haystack.size() < needle.size()) {
            return false;
        }
        const auto it = std::search(
            haystack.begin(),
            haystack.end(),
            needle.begin(),
            needle.end(),
            [](unsigned char a, unsigned char b) {
                return std::tolower(a) == std::tolower(b);
            }
        );
        return it != haystack.end();
    }

    std::vector<nao::model::AppConfigItem> default_apps() {
        return {
            {"mirror", "Display Mirror", "assets/icons/display.png", "/home/naomi/.local/bin/hdmi-dp-mirror.sh", true},
            {"sysinfo", "System Info", "assets/icons/info.png", "fastfetch", true},
            {"dolphin", "Dolphin", "org.kde.dolphin", "dolphin", false},
            {"firefox", "Firefox", "firefox", "firefox", false},
            {"steam", "Steam", "steam", "steam", false},
            {"settings", "Settings", "assets/icons/settings.png", "", false}
        };
    }
} // namespace nao::app