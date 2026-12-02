#include "shell/bottom_bar/bottom_bar_config_loader.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace nao::shell {
    namespace {

    std::string trim(const std::string& s) {
        size_t start = 0;
        while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
            ++start;
        }
        size_t end = s.size();
        while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
            --end;
        }
        return s.substr(start, end - start);
    }

    std::string strip_comment_outside_quotes(const std::string& line) {
        bool in_quotes = false;
        char quote_char = '\0';
        for (size_t i = 0; i < line.size(); ++i) {
            const char ch = line[i];
            if ((ch == '"' || ch == '\'') && (i == 0 || line[i - 1] != '\\')) {
                if (!in_quotes) {
                    in_quotes = true;
                    quote_char = ch;
                } else if (quote_char == ch) {
                    in_quotes = false;
                }
            } else if (ch == '#' && !in_quotes) {
                return line.substr(0, i);
            }
        }
        return line;
    }

    std::string unquote(const std::string& raw) {
        const std::string s = trim(raw);
        if (s.size() >= 2 && ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\''))) {
            return s.substr(1, s.size() - 2);
        }
        return s;
    }

    std::string to_lower(std::string s) {
        for (char& ch : s) {
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
        return s;
    }

    bool parse_bool(const std::string& val, bool fallback) {
        const std::string low = to_lower(trim(val));
        if (low == "true") {
            return true;
        }
        if (low == "false") {
            return false;
        }
        return fallback;
    }

    int parse_int(const std::string& val, int fallback) {
        try {
            size_t idx = 0;
            const int parsed = std::stoi(trim(val), &idx, 10);
            return idx == 0 ? fallback : parsed;
        } catch (...) {
            return fallback;
        }
    }

    float normalize_channel(float v) noexcept {
        if (v > 1.0f) {
            return std::clamp(v / 255.0f, 0.0f, 1.0f);
        }
        return std::clamp(v, 0.0f, 1.0f);
    }

    RgbaColor parse_rgba_array(const std::string& val, const RgbaColor& fallback) {
        std::string inner = trim(val);
        if (inner.size() >= 2 && inner.front() == '[' && inner.back() == ']') {
            inner = trim(inner.substr(1, inner.size() - 2));
        }

        std::stringstream ss(inner);
        std::string item;
        float c[4]{0.0f, 0.0f, 0.0f, 1.0f};
        int count = 0;

        while (std::getline(ss, item, ',') && count < 4) {
            const std::string part = trim(item);
            if (part.empty()) {
                return fallback;
            }
            try {
                size_t idx = 0;
                const float f = std::stof(part, &idx);
                if (idx == 0) {
                    return fallback;
                }
                c[count] = normalize_channel(f);
                ++count;
            } catch (...) {
                return fallback;
            }
        }

        if (count < 3) {
            return fallback;
        }

        return RgbaColor{c[0], c[1], c[2], count == 4 ? c[3] : 1.0f};
    }

    SlotShape parse_shape(const std::string& val, SlotShape fallback) {
        const std::string low = to_lower(unquote(val));
        if (low == "box" || low == "rect" || low == "square") {
            return SlotShape::Box;
        }
        if (low == "circle" || low == "round") {
            return SlotShape::Circle;
        }
        return fallback;
    }

    HoverStyle parse_hover_style(const std::string& val, HoverStyle fallback) {
        const std::string low = to_lower(unquote(val));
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
            const std::string clean = trim(strip_comment_outside_quotes(line));
            if (clean.empty()) {
                continue;
            }

            if (clean.front() == '[' && clean.back() == ']') {
                section = to_lower(trim(clean.substr(1, clean.size() - 2)));
                continue;
            }

            const auto eq = clean.find('=');
            if (eq == std::string::npos) {
                continue;
            }

            const std::string key = to_lower(trim(clean.substr(0, eq)));
            const std::string val = trim(clean.substr(eq + 1));

            if (section.empty() || section == "bar") {
                if (key == "enabled") cfg.enabled = parse_bool(val, cfg.enabled);
                else if (key == "height") cfg.height = std::max(24, parse_int(val, cfg.height));
                else if (key == "icon_size") cfg.icon_size = std::max(12, parse_int(val, cfg.icon_size));
                else if (key == "spacing") cfg.spacing = std::max(0, parse_int(val, cfg.spacing));
            }

            if (section.empty() || section == "style" || section == "bar") {
                if (key == "shape") cfg.shape = parse_shape(val, cfg.shape);
                else if (key == "hover_style") cfg.hover_style = parse_hover_style(val, cfg.hover_style);
                else if (key == "circle_segments") cfg.circle_segments = std::clamp(parse_int(val, cfg.circle_segments), 8, 96);
                else if (key == "hover_padding") cfg.hover_padding = std::clamp(parse_int(val, cfg.hover_padding), 0, 24);
                else if (key == "corner_length") cfg.corner_length = std::clamp(parse_int(val, cfg.corner_length), 2, 32);
                else if (key == "corner_thickness") cfg.corner_thickness = std::clamp(parse_int(val, cfg.corner_thickness), 1, 8);
                else if (key == "accent_height") cfg.accent_height = std::clamp(parse_int(val, cfg.accent_height), 1, 10);
            }

            if (section.empty() || section == "colors" || section == "bar") {
                if (key == "bar_bg") cfg.bar_bg = parse_rgba_array(val, cfg.bar_bg);
                else if (key == "slot_bg") cfg.slot_bg = parse_rgba_array(val, cfg.slot_bg);
                else if (key == "slot_hover_bg") cfg.slot_hover_bg = parse_rgba_array(val, cfg.slot_hover_bg);
                else if (key == "hover_fill") cfg.hover_fill = parse_rgba_array(val, cfg.hover_fill);
                else if (key == "hover_accent") cfg.hover_accent = parse_rgba_array(val, cfg.hover_accent);
                else if (key == "corner_color") cfg.corner_color = parse_rgba_array(val, cfg.corner_color);
            }
        }

        return cfg;
    }
} // namespace nao::shell