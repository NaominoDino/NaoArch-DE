#include "shell/shortcuts_config.hpp"
#include "config/config_parse.hpp"
#include <X11/keysym.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>

namespace nao::shell {
    namespace {
    std::string normalize_binding(std::string_view raw) {
        std::string cleaned = config::to_lower(config::trim(config::unquote(raw)));
        std::string compact;
        compact.reserve(cleaned.size());
        for (unsigned char ch : cleaned) {
            if (!std::isspace(ch)) {
                compact.push_back(static_cast<char>(ch));
            }
        }
        return compact;
    }

    uint32_t parse_keysym_from_binding(std::string_view binding, uint32_t fallback) noexcept {
        const auto plus = binding.rfind('+');
        const std::string_view key_part = (plus == std::string_view::npos) ? binding : binding.substr(plus + 1);

        if (key_part == "enter" || key_part == "return") {
            return XK_Return;
        }
        if (key_part == "f4") {
            return XK_F4;
        }
        return fallback;
    }

    bool has_alt_modifier(std::string_view binding, bool fallback) noexcept {
        if (binding.find("alt") != std::string_view::npos) {
            return true;
        }
        if (binding.empty()) {
            return fallback;
        }
        return false;
    }

    } // namespace

    ShortcutsConfig load_shortcuts_config(const std::string& path) {
        ShortcutsConfig cfg{};

        std::ifstream in(path);
        if (!in.is_open()) {
            std::cerr << "ShortcutsConfig: using defaults (could not open '" << path << "')\n";
            return cfg;
        }

        std::string section;
        std::string line;
        while (std::getline(in, line)) {
            const std::string clean = config::trim(config::strip_comment_outside_quotes(line));
            if (clean.empty()) {
                continue;
            }

            if (clean.front() == '[' && clean.back() == ']') {
                section = config::to_lower(config::trim(std::string_view(clean).substr(1, clean.size() - 2)));
                continue;
            }

            const auto eq = clean.find('=');
            if (eq == std::string::npos) {
                continue;
            }

            if (!section.empty() && section != "shortcuts") {
                continue;
            }

            const std::string key = config::to_lower(config::trim(std::string_view(clean).substr(0, eq)));
            const std::string norm = normalize_binding(std::string_view(clean).substr(eq + 1));

            if (key == "toggle_fullscreen") {
                cfg.alt_required_fullscreen = has_alt_modifier(norm, cfg.alt_required_fullscreen);
                cfg.fullscreen_keysym = parse_keysym_from_binding(norm, cfg.fullscreen_keysym);
            } else if (key == "close_window") {
                cfg.alt_required_close = has_alt_modifier(norm, cfg.alt_required_close);
                cfg.close_keysym = parse_keysym_from_binding(norm, cfg.close_keysym);
            }
        }

        return cfg;
    }

    bool handle_shortcut_key(
        WindowController& window_controller,
        const ShortcutsConfig& config,
        uint32_t keysym,
        bool alt_pressed
    ) noexcept {
        if (!window_controller.has_any_visible_window()) {
            return false;
        }

        const auto& wins = window_controller.windows();
        std::string_view active_id;
        for (auto it = wins.rbegin(); it != wins.rend(); ++it) {
            if (*it != nullptr && (*it)->visible()) {
                active_id = (*it)->id();
                break;
            }
        }
        if (active_id.empty()) {
            return false;
        }

        if ((!config.alt_required_fullscreen || alt_pressed) && keysym == config.fullscreen_keysym) {
            window_controller.toggle_fullscreen_window(active_id);
            return true;
        }

        if ((!config.alt_required_close || alt_pressed) && keysym == config.close_keysym) {
            window_controller.close_window(active_id);
            return true;
        }

        return false;
    }
} // namespace nao::shell