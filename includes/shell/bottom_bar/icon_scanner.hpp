// includes/shell/bottom_bar/icon_scanner.hpp
#pragma once

#include <string>
#include <vector>

namespace nao::shell {

struct IconCandidate {
    std::string name; // e.g. "steam.png"
    std::string path; // full path or relative asset path
};

// Extracts the executable stem from exec_cmd (e.g. "exec steam" -> "steam"),
// scans local_dir and common system icon directories, and puts matches first.
std::vector<IconCandidate> list_icons_for_exec(
    const std::string& exec_cmd,
    const std::string& local_dir = "assets/icons"
);

} // namespace nao::shell