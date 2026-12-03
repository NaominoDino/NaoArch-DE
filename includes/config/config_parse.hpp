#pragma once

#include "shell/bottom_bar/bottom_bar_config_loader.hpp"

#include <filesystem>
#include <string>
#include <string_view>

namespace nao::config {
    [[nodiscard]] std::string read_trimmed_file(const std::filesystem::path& path);

    [[nodiscard]] std::string trim(std::string_view s);
    [[nodiscard]] std::string to_lower(std::string_view s);
    [[nodiscard]] std::string strip_comment_outside_quotes(std::string_view line);
    [[nodiscard]] std::string unquote(std::string_view raw);

    [[nodiscard]] bool parse_bool(std::string_view val, bool fallback) noexcept;
    [[nodiscard]] int parse_int(std::string_view val, int fallback) noexcept;
    [[nodiscard]] nao::shell::RgbaColor parse_rgba_array(
        std::string_view val,
        const nao::shell::RgbaColor& fallback
    ) noexcept;
} // namespace nao::config