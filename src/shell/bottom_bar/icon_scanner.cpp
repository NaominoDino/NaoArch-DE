// src/shell/bottom_bar/icon_scanner.cpp
#include "shell/bottom_bar/icon_scanner.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string_view>
#include <unordered_set>

namespace fs = std::filesystem;
    namespace nao::shell {
    namespace {
        std::string to_lower(std::string_view sv) {
            std::string out;
            out.reserve(sv.size());
            for (unsigned char c : sv) {
                out.push_back(static_cast<char>(std::tolower(c)));
            }
            return out;
        }

        std::string extract_exec_token(std::string_view raw) {
            // Trim leading whitespace
            while (!raw.empty() && std::isspace(static_cast<unsigned char>(raw.front()))) {
                raw.remove_prefix(1);
            }
            // Strip leading "exec "
            if (raw.size() >= 5 && to_lower(raw.substr(0, 5)) == "exec ") {
                raw.remove_prefix(5);
                while (!raw.empty() && std::isspace(static_cast<unsigned char>(raw.front()))) {
                    raw.remove_prefix(1);
                }
            }
            // Take first token (before arguments)
            const std::size_t space_pos = raw.find_first_of(" \t");
            if (space_pos != std::string_view::npos) {
                raw = raw.substr(0, space_pos);
            }
            // Take filename stem (e.g. "/usr/bin/steam" -> "steam")
            return to_lower(fs::path(raw).stem().string());
        }

        bool is_supported_icon(const fs::path& p) {
            const std::string ext = to_lower(p.extension().string());
            return ext == ".png" || ext == ".svg";
        }

        void scan_dir(
            const fs::path& dir,
            std::unordered_set<std::string>& seen_paths,
            std::vector<IconCandidate>& out
        ) {
            std::error_code ec;
            if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) {
                return;
            }

            for (const auto& entry : fs::directory_iterator(dir, ec)) {
                if (ec || !entry.is_regular_file(ec)) {
                    continue;
                }
                const fs::path& path = entry.path();
                if (!is_supported_icon(path)) {
                    continue;
                }
                const std::string path_str = path.string();
                if (!seen_paths.insert(path_str).second) {
                    continue;
                }
                out.push_back(IconCandidate{
                    path.filename().string(),
                    path_str
                });
            }
        }
    } // namespace

    std::vector<IconCandidate> list_icons_for_exec(
        const std::string& exec_cmd,
        const std::string& local_dir
    ) {
        const std::string token = extract_exec_token(exec_cmd);

        std::vector<IconCandidate> candidates;
        std::unordered_set<std::string> seen;

        scan_dir(fs::path(local_dir), seen, candidates);
        scan_dir(fs::path("/usr/share/pixmaps"), seen, candidates);
        scan_dir(fs::path("/usr/share/icons/hicolor/48x48/apps"), seen, candidates);
        scan_dir(fs::path("/usr/share/icons/hicolor/64x64/apps"), seen, candidates);
        scan_dir(fs::path("/usr/share/icons/hicolor/scalable/apps"), seen, candidates);

        std::sort(candidates.begin(), candidates.end(), [&](const IconCandidate& a, const IconCandidate& b) {
            const std::string la = to_lower(a.name);
            const std::string lb = to_lower(b.name);
            const bool match_a = !token.empty() && la.find(token) != std::string::npos;
            const bool match_b = !token.empty() && lb.find(token) != std::string::npos;
            if (match_a != match_b) {
                return match_a; // Matching icons first
            }
            return la < lb;
        });

        return candidates;
    }
} // namespace nao::shell