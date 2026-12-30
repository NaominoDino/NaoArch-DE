// src/platform/x11_session.cpp
#include "platform/x11_session.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <csignal>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <sys/types.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>
#include <X11/Xlib.h>

namespace nao::platform {
namespace {

namespace fs = std::filesystem;

bool has_x11_socket(int display_num) {
    std::error_code ec;
    const fs::path sock_path = fs::path("/tmp/.X11-unix") / ("X" + std::to_string(display_num));
    return fs::exists(sock_path, ec);
}

std::vector<int> list_existing_display_nums() {
    std::vector<int> display_nums;
    std::error_code ec;
    const fs::path unix_dir("/tmp/.X11-unix");
    if (!fs::exists(unix_dir, ec) || !fs::is_directory(unix_dir, ec)) {
        return display_nums;
    }

    for (const auto& entry : fs::directory_iterator(unix_dir, ec)) {
        if (ec) {
            break;
        }
        const std::string name = entry.path().filename().string();
        if (name.size() >= 2 && name[0] == 'X') {
            bool digits_only = true;
            for (size_t i = 1; i < name.size(); ++i) {
                if (!std::isdigit(static_cast<unsigned char>(name[i]))) {
                    digits_only = false;
                    break;
                }
            }
            if (digits_only) {
                display_nums.push_back(std::atoi(name.c_str() + 1));
            }
        }
    }

    std::sort(display_nums.begin(), display_nums.end());
    return display_nums;
}

int pick_free_display_num(const std::vector<int>& existing) {
    int candidate = 1;
    while (std::find(existing.begin(), existing.end(), candidate) != existing.end()) {
        ++candidate;
    }
    return candidate;
}

// vt_arg empty: Xorg picks a free VT and switches to it by itself.
bool start_xorg_on_display(int display_num, const std::string& vt_arg) {
    const std::string display_arg = ":" + std::to_string(display_num);

    const pid_t pid = ::fork();
    if (pid < 0) {
        std::cerr << "[x11] fork() failed: " << std::strerror(errno) << "\n" << std::flush;
        return false;
    }

    if (pid == 0) {
        std::vector<const char*> args{"Xorg", display_arg.c_str()};
        if (!vt_arg.empty()) {
            // Stay in this login session, so sound keeps working.
            args.push_back(vt_arg.c_str());
            args.push_back("-keeptty");
        }
        args.insert(args.end(), {"-nolisten", "tcp", "-noreset", nullptr});
        ::execvp("Xorg", const_cast<char* const*>(args.data()));
        _exit(127);
    }

    std::cout << "[x11] launched Xorg " << display_arg << " " << vt_arg
              << " (pid=" << pid << ")\n" << std::flush;

    // The socket appears before the server is ready, so wait for a real connection.
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < deadline) {
        int status = 0;
        if (::waitpid(pid, &status, WNOHANG) != 0) { // exited (or already reaped)
            std::cerr << "[x11] Xorg exited early, see the Xorg log\n" << std::flush;
            return false;
        }
        if (has_x11_socket(display_num)) {
            if (::Display* dpy = ::XOpenDisplay(display_arg.c_str())) {
                ::XCloseDisplay(dpy);
                // Kept in the environment so it survives execv().
                ::setenv("NAO_XORG_PID", std::to_string(pid).c_str(), 1);
                return true;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    ::kill(pid, SIGTERM);
    ::waitpid(pid, nullptr, 0);
    return false;
}

} // namespace

bool should_use_x11_backend() noexcept {
    const char* force_drm = std::getenv("NAO_FORCE_DRM");
    if (force_drm != nullptr && force_drm[0] != '\0' && force_drm[0] != '0') {
        return false;
    }
    const char* env_display = std::getenv("DISPLAY");
    return env_display != nullptr && env_display[0] != '\0';
}

std::string resolve_x11_display_for_reexec() {
    const char* current_display = std::getenv("DISPLAY");
    if (current_display != nullptr && current_display[0] != '\0') {
        return std::string(current_display);
    }

    // Never reuse another X server: it may be on a different VT.
    const int new_display = pick_free_display_num(list_existing_display_nums());

    std::string tty;
    std::ifstream("/sys/class/tty/tty0/active") >> tty;
    const bool have_vt = tty.rfind("tty", 0) == 0;

    if ((have_vt && start_xorg_on_display(new_display, "vt" + tty.substr(3))) ||
        start_xorg_on_display(new_display, "")) {
        return ":" + std::to_string(new_display);
    }

    return {};
}

std::string resolve_xauthority_for_reexec() {
    const char* current_auth = std::getenv("XAUTHORITY");
    std::error_code ec;
    if (current_auth != nullptr && current_auth[0] != '\0' && fs::exists(current_auth, ec)) {
        return std::string(current_auth);
    }

    const char* xdg_runtime = std::getenv("XDG_RUNTIME_DIR");
    if (xdg_runtime != nullptr && xdg_runtime[0] != '\0') {
        const fs::path candidate = fs::path(xdg_runtime) / "Xauthority";
        if (fs::exists(candidate, ec) && fs::file_size(candidate, ec) > 0) {
            return candidate.string();
        }
    }

    const fs::path uid_runtime = fs::path("/run/user") / std::to_string(::getuid()) / "Xauthority";
    if (fs::exists(uid_runtime, ec) && fs::file_size(uid_runtime, ec) > 0) {
        return uid_runtime.string();
    }

    const char* home = std::getenv("HOME");
    if (home != nullptr && home[0] != '\0') {
        const fs::path home_auth = fs::path(home) / ".Xauthority";
        if (fs::exists(home_auth, ec) && fs::file_size(home_auth, ec) > 0) {
            return home_auth.string();
        }
    }

    const fs::path run_user_dir = fs::path("/run/user") / std::to_string(::getuid());
    if (fs::exists(run_user_dir, ec) && fs::is_directory(run_user_dir, ec)) {
        for (const auto& entry : fs::directory_iterator(run_user_dir, ec)) {
            if (ec) {
                break;
            }
            const std::string fname = entry.path().filename().string();
            if (fname.rfind("xauth", 0) == 0 && fs::is_regular_file(entry.path(), ec) &&
                fs::file_size(entry.path(), ec) > 0) {
                return entry.path().string();
            }
        }
    }

    return {};
}

void perform_reexec_with_target(nao::shell::RenderTargetBackend target, const char* argv0) {
    char self_exe[4096]{};
    const ssize_t len = ::readlink("/proc/self/exe", self_exe, sizeof(self_exe) - 1);

    std::string exe_path;
    if (len > 0) {
        self_exe[len] = '\0';
        exe_path.assign(self_exe, static_cast<size_t>(len));
    } else if (argv0 != nullptr && argv0[0] != '\0') {
        exe_path = argv0;
    } else {
        exe_path = "/proc/self/exe";
    }

    std::string x11_display;
    if (target != nao::shell::RenderTargetBackend::DrmKms) {
        x11_display = resolve_x11_display_for_reexec();
        if (x11_display.empty()) {
            std::cerr << "[display] X11 failed to start, going back to DRM/KMS\n" << std::flush;
            target = nao::shell::RenderTargetBackend::DrmKms;
        }
    }

    if (target == nao::shell::RenderTargetBackend::DrmKms) {
        ::setenv("NAO_FORCE_DRM", "1", 1);
    } else {
        ::setenv("NAO_FORCE_DRM", "0", 1);
        ::setenv("DISPLAY", x11_display.c_str(), 1);

        const std::string x11_auth = resolve_xauthority_for_reexec();
        if (!x11_auth.empty()) {
            ::setenv("XAUTHORITY", x11_auth.c_str(), 1);
        }
    }

    char arg0[] = "naoarch-de";
    char* const argv_exec[] = {arg0, nullptr};

    std::cout << "[display] re-execing into "
              << (target == nao::shell::RenderTargetBackend::DrmKms ? "DRM/KMS" : "X11")
              << " via " << exe_path << "\n" << std::flush;

    ::execv(exe_path.c_str(), argv_exec);
    std::cerr << "[display] execv failed for '" << exe_path
              << "': " << std::strerror(errno) << "\n" << std::flush;
}

void cleanup_x11_session() noexcept {
    const char* env = std::getenv("NAO_XORG_PID");
    const pid_t pid = env != nullptr ? static_cast<pid_t>(std::atoi(env)) : -1;
    if (pid <= 0) {
        return; // we did not start this X server
    }

    ::kill(pid, SIGTERM);
    bool gone = false;
    for (int i = 0; i < 100 && !gone; ++i) {
        int status = 0;
        gone = ::waitpid(pid, &status, WNOHANG) != 0;
        if (!gone) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }
    if (!gone) {
        ::kill(pid, SIGKILL);
        ::waitpid(pid, nullptr, 0);
    }
    ::unsetenv("NAO_XORG_PID");
    ::unsetenv("DISPLAY");
}

} // namespace nao::platform