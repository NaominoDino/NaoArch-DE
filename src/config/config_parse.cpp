#include "config/config_parse.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string_view>

namespace nao::config {
    namespace {

    float normalize_channel(float v) noexcept {
        if (!std::isfinite(v)) {
            return 0.0f;
        }
        if (v > 1.0f) {
            return std::clamp(v / 255.0f, 0.0f, 1.0f);
        }
        return std::clamp(v, 0.0f, 1.0f);
    }

    bool try_parse_float(std::string_view sv, float& out) noexcept {
        const std::string trimmed = trim(sv);
        if (trimmed.empty()) {
            return false;
        }
        try {
            size_t idx = 0;
            const float parsed = std::stof(trimmed, &idx);
            if (idx == 0 || !std::isfinite(parsed)) {
                return false;
            }
            out = parsed;
            return true;
        } catch (...) {
            return false;
        }
    }

    } // namespace

    std::string read_trimmed_file(const std::filesystem::path& path) {
        std::error_code ec;
        if (!std::filesystem::exists(path, ec) || ec) {
            return {};
        }

        std::ifstream file(path);
        if (!file.is_open()) {
            return {};
        }

        std::ostringstream buffer;
        buffer << file.rdbuf();
        std::string value = buffer.str();
        while (!value.empty() &&
               (value.back() == '\n' || value.back() == '\r' ||
                value.back() == ' ' || value.back() == '\t')) {
            value.pop_back();
        }
        return value;
    }

    std::string trim(std::string_view s) {
        size_t start = 0;
        while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
            ++start;
        }
        size_t end = s.size();
        while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
            --end;
        }
        return std::string(s.substr(start, end - start));
    }

    std::string to_lower(std::string_view s) {
        std::string out(s);
        for (char& ch : out) {
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
        return out;
    }

    std::string strip_comment_outside_quotes(std::string_view line) {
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
                return std::string(line.substr(0, i));
            }
        }
        return std::string(line);
    }

    std::string unquote(std::string_view raw) {
        const std::string s = trim(raw);
        if (s.size() >= 2 &&
            ((s.front() == '"' && s.back() == '"') ||
             (s.front() == '\'' && s.back() == '\''))) {
            return s.substr(1, s.size() - 2);
        }
        return s;
    }

    bool parse_bool(std::string_view val, bool fallback) noexcept {
        const std::string low = to_lower(trim(val));
        if (low == "true") {
            return true;
        }
        if (low == "false") {
            return false;
        }
        return fallback;
    }

    int parse_int(std::string_view val, int fallback) noexcept {
        const std::string s = trim(val);
        if (s.empty()) {
            return fallback;
        }
        int parsed = 0;
        const auto* begin = s.data();
        const auto* end = s.data() + s.size();
        const auto [ptr, ec] = std::from_chars(begin, end, parsed, 10);
        if (ec != std::errc{} || ptr == begin) {
            return fallback;
        }
        return parsed;
    }

    nao::shell::RgbaColor parse_rgba_array(
        std::string_view val,
        const nao::shell::RgbaColor& fallback
    ) noexcept {
        std::string inner = trim(val);
        if (inner.size() >= 2 && inner.front() == '[' && inner.back() == ']') {
            inner = trim(std::string_view(inner).substr(1, inner.size() - 2));
        }

        float c[4]{0.0f, 0.0f, 0.0f, 1.0f};
        int count = 0;
        size_t start = 0;

        while (start <= inner.size() && count < 4) {
            const size_t comma = inner.find(',', start);
            const std::string_view part = (comma == std::string::npos)
                ? std::string_view(inner).substr(start)
                : std::string_view(inner).substr(start, comma - start);

            float f = 0.0f;
            if (!try_parse_float(part, f)) {
                return fallback;
            }
            c[count] = normalize_channel(f);
            ++count;

            if (comma == std::string::npos) {
                break;
            }
            start = comma + 1;
        }

        if (count < 3) {
            return fallback;
        }

        return nao::shell::RgbaColor{c[0], c[1], c[2], count == 4 ? c[3] : 1.0f};
    }
} // namespace nao::config