#include "shell/bottom_bar/bottom_bar_config_loader.hpp"
#include "config/config_parse.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>

namespace nao::shell {
    namespace {

    SlotShape parse_shape(std::string_view val, SlotShape fallback) {
        const std::string low = config::to_lower(config::unquote(val));
        if (low == "box" || low == "rect" || low == "square") {
            return SlotShape::Box;
        }
        if (low == "circle" || low == "round") {
            return SlotShape::Circle;
        }
        return fallback;
    }

    HoverStyle parse_hover_style(std::string_view val, HoverStyle fallback) {
        const std::string low = config::to_lower(config::unquote(val));
        if (low == "pill" || low == "bar") {
            return HoverStyle::Pill;
        }
        if (low == "outline" || low == "border") {
            return HoverStyle::Outline;
        }
        if (low == "corners" || low == "brackets") {
            return HoverStyle::Corners;
        }
        return fallback;
    }

    BarBackgroundMode parse_background_mode(std::string_view val, BarBackgroundMode fallback) {
        const std::string low = config::to_lower(config::unquote(val));
        if (low == "full" || low == "fullscreen" || low == "full_width") {
            return BarBackgroundMode::Full;
        }
        if (low == "spatial" || low == "icons" || low == "dock") {
            return BarBackgroundMode::Spatial;
        }
        return fallback;
    }

    } // namespace

    BottomBarConfig load_bottom_bar_config(const std::string& path) {
        BottomBarConfig cfg;

        std::ifstream in(path);
        if (!in.is_open()) {
            std::cerr << "BottomBarConfig: using defaults (could not open '" << path << "')\n";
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

            const std::string key = config::to_lower(config::trim(std::string_view(clean).substr(0, eq)));
            const std::string val = config::trim(std::string_view(clean).substr(eq + 1));

            if (section.empty() || section == "bar") {
                if (key == "enabled") cfg.enabled = config::parse_bool(val, cfg.enabled);
                else if (key == "height") cfg.height = std::max(24, config::parse_int(val, cfg.height));
                else if (key == "icon_size") cfg.icon_size = std::max(12, config::parse_int(val, cfg.icon_size));
                else if (key == "spacing") cfg.spacing = std::max(0, config::parse_int(val, cfg.spacing));
                else if (key == "transparency") {
                    cfg.transparency = std::clamp(config::parse_int(val, cfg.transparency), 0, 100);
                    cfg.bar_bg.a = 1.0f - (static_cast<float>(cfg.transparency) / 100.0f);
                }
            }

            if (section.empty() || section == "style" || section == "bar") {
                if (key == "shape") cfg.shape = parse_shape(val, cfg.shape);
                else if (key == "hover_style") cfg.hover_style = parse_hover_style(val, cfg.hover_style);
                else if (key == "background_mode" || key == "bg_mode") {
                    cfg.background_mode = parse_background_mode(val, cfg.background_mode);
                }
                else if (key == "circle_segments") cfg.circle_segments = std::clamp(config::parse_int(val, cfg.circle_segments), 8, 96);
                else if (key == "hover_padding") cfg.hover_padding = std::clamp(config::parse_int(val, cfg.hover_padding), 0, 24);
                else if (key == "corner_length") cfg.corner_length = std::clamp(config::parse_int(val, cfg.corner_length), 2, 32);
                else if (key == "corner_thickness") cfg.corner_thickness = std::clamp(config::parse_int(val, cfg.corner_thickness), 1, 8);
                else if (key == "accent_height") cfg.accent_height = std::clamp(config::parse_int(val, cfg.accent_height), 1, 10);
            }

            if (section.empty() || section == "colors" || section == "bar") {
                if (key == "bar_bg") {
                    cfg.bar_bg = config::parse_rgba_array(val, cfg.bar_bg);
                    cfg.transparency = static_cast<int>(
                        std::lround((1.0f - std::clamp(cfg.bar_bg.a, 0.0f, 1.0f)) * 100.0f)
                    );
                }
                else if (key == "slot_bg") cfg.slot_bg = config::parse_rgba_array(val, cfg.slot_bg);
                else if (key == "slot_hover_bg") cfg.slot_hover_bg = config::parse_rgba_array(val, cfg.slot_hover_bg);
                else if (key == "hover_fill") cfg.hover_fill = config::parse_rgba_array(val, cfg.hover_fill);
                else if (key == "hover_accent") cfg.hover_accent = config::parse_rgba_array(val, cfg.hover_accent);
                else if (key == "corner_color") cfg.corner_color = config::parse_rgba_array(val, cfg.corner_color);
            }
        }

        return cfg;
    }
} // namespace nao::shell