#pragma once

#include "compositor/window_controller.hpp"

#include <cstdint>
#include <string>

namespace nao::shell {
    struct ShortcutsConfig {
        bool alt_required_fullscreen = true;
        uint32_t fullscreen_keysym = 0xff0d; // XK_Return

        bool alt_required_close = true;
        uint32_t close_keysym = 0xffc1;      // XK_F4
    };

    ShortcutsConfig load_shortcuts_config(const std::string& path);

    bool handle_shortcut_key(
        WindowController& window_controller,
        const ShortcutsConfig& config,
        uint32_t keysym,
        bool alt_pressed
    ) noexcept;
} // namespace nao::shell