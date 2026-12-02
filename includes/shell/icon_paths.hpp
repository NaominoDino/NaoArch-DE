#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace nao::shell::icon_paths {
    inline const std::vector<std::filesystem::path> kSearchRoots = {
        "/usr/share/icons/hicolor/128x128/apps",
        "/usr/share/icons/hicolor/96x96/apps",
        "/usr/share/icons/hicolor/64x64/apps",
        "/usr/share/icons/hicolor/48x48/apps",
        "/usr/share/icons/hicolor/32x32/apps",
        "/usr/share/icons/hicolor/256x256/apps",
        "/usr/share/icons/hicolor/scalable/apps",
        "/usr/share/pixmaps"
    };

    inline const std::vector<std::string> kExtensions = {
        ".png",
        ".jpg",
        ".jpeg",
        ".bmp",
        ".tga",
        ".gif",
        ".svg"
    };

    inline const std::vector<std::string> kStbiExtensions = {
        ".png",
        ".jpg",
        ".jpeg",
        ".bmp",
        ".tga",
        ".gif",
        ".psd",
        ".ppm",
        ".pgm",
        ".pnm"
    };

    inline bool is_stbi_supported_ext(std::string_view ext) noexcept {
        for (const auto& supported : kStbiExtensions) {
            if (ext == supported) {
                return true;
            }
        }
        return false;
    }

    inline std::vector<std::string> build_desktop_candidates(
        std::string_view id,
        std::string_view exec,
        std::string_view icon_name
    ) {
        std::vector<std::string> names;

        auto add_stem = [&names](std::string_view raw) {
            if (raw.empty()) {
                return;
            }
            const auto space_pos = raw.find_first_of(" \t");
            const std::string_view cmd = (space_pos == std::string_view::npos)
                ? raw
                : raw.substr(0, space_pos);
            const std::string stem = std::filesystem::path(cmd).stem().string();
            if (stem.empty()) {
                return;
            }
            const std::string candidate = stem + ".desktop";
            for (const auto& existing : names) {
                if (existing == candidate) {
                    return;
                }
            }
            names.push_back(candidate);
        };

        add_stem(id);
        add_stem(exec);
        add_stem(icon_name);

        return names;
    }
} // namespace nao::shell::icon_paths