#include "app/process_lifecycle.hpp"

#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <grp.h>
#include <iostream>
#include <mutex>
#include <string>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;

namespace nao::app {
    namespace {
        RuntimeFlags* g_flags = nullptr;
        std::mutex g_children_mutex;
        std::vector<pid_t> g_spawned_pids;

        void on_term_signal(int sig) noexcept {
            if (g_flags != nullptr) {
                g_flags->signal_num.store(sig, std::memory_order_relaxed);
                g_flags->running.store(false, std::memory_order_relaxed);
            }
        }

        void on_sigchld(int /*sig*/) noexcept {
            while (::waitpid(-1, nullptr, WNOHANG) > 0) {
            }
        }

        void track_child_pid(pid_t pid) {
            if (pid <= 0) {
                return;
            }
            std::lock_guard<std::mutex> lock(g_children_mutex);
            g_spawned_pids.push_back(pid);
        }

        void apply_user_audio_env(const std::string& runtime_dir) noexcept {
            if (runtime_dir.empty()) {
                return;
            }

            std::error_code ec;
            const std::string pulse_sock = runtime_dir + "/pulse/native";
            const std::string pipewire_sock = runtime_dir + "/pipewire-0";

            const std::string pulse_server = "unix:" + pulse_sock;
            ::setenv("PULSE_SERVER", pulse_server.c_str(), 1);
            ::setenv("PIPEWIRE_RUNTIME_DIR", runtime_dir.c_str(), 1);

            if (fs::exists(pipewire_sock, ec)) {
                ::setenv("PIPEWIRE_REMOTE", "pipewire-0", 1);
            } else {
                ::unsetenv("PIPEWIRE_REMOTE");
            }

            if (!fs::exists(pipewire_sock, ec) && !fs::exists(pulse_sock, ec)) {
                std::cerr << "AudioEnv: sockets not yet present in " << runtime_dir
                          << ", keeping socket-activation env\n";
            }

            ::unsetenv("PIPEWIRE_NODE");
            ::unsetenv("PULSE_SINK");
        }

        void prepare_child_session(const TargetUser& user) {
            if (!user.valid) {
                return;
            }

            if (::geteuid() == 0 && user.uid != 0) {
                if (::initgroups(user.name.c_str(), user.gid) != 0) {
                    std::cerr << "Input: initgroups failed for " << user.name
                              << ": " << std::strerror(errno) << "\n";
                    _exit(126);
                }
                if (::setgid(user.gid) != 0) {
                    std::cerr << "Input: setgid failed for " << user.gid
                              << ": " << std::strerror(errno) << "\n";
                    _exit(126);
                }
                if (::setuid(user.uid) != 0) {
                    std::cerr << "Input: setuid failed for " << user.uid
                              << ": " << std::strerror(errno) << "\n";
                    _exit(126);
                }
            }

            const std::string runtime_dir = "/run/user/" + std::to_string(user.uid);
            const std::string bus_path = runtime_dir + "/bus";
            std::error_code ec;

            ::setenv("XDG_RUNTIME_DIR", runtime_dir.c_str(), 1);
            if (fs::exists(bus_path, ec)) {
                const std::string bus_addr = "unix:path=" + bus_path;
                ::setenv("DBUS_SESSION_BUS_ADDRESS", bus_addr.c_str(), 1);
            } else {
                ::unsetenv("DBUS_SESSION_BUS_ADDRESS");
            }

            apply_user_audio_env(runtime_dir);

            if (!user.home.empty()) {
                ::setenv("HOME", user.home.c_str(), 1);
            }
            ::setenv("USER", user.name.c_str(), 1);
            ::setenv("LOGNAME", user.name.c_str(), 1);

            const std::string xauth = resolve_user_xauthority(user);
            if (!xauth.empty()) {
                ::setenv("XAUTHORITY", xauth.c_str(), 1);
            } else {
                ::unsetenv("XAUTHORITY");
            }

            ::unsetenv("SUDO_UID");
            ::unsetenv("SUDO_GID");
            ::unsetenv("SUDO_USER");
            ::unsetenv("SUDO_COMMAND");
        }
    } // namespace

    void install_signal_handlers(RuntimeFlags& flags) noexcept {
        g_flags = &flags;
        std::signal(SIGINT, on_term_signal);
        std::signal(SIGTERM, on_term_signal);
        std::signal(SIGCHLD, on_sigchld);
    }

    void launch_app_command(const std::string& cmd) {
        if (cmd.empty()) {
            return;
        }

        const TargetUser target = resolve_target_user();

        const pid_t pid = ::fork();
        if (pid < 0) {
            std::cerr << "Input: fork() failed for command '" << cmd << "'\n";
            return;
        }

        if (pid == 0) {
            ::setpgid(0, 0);
            prepare_child_session(target);
            ::execl("/bin/sh", "sh", "-c", cmd.c_str(), static_cast<char*>(nullptr));
            _exit(127);
        }

        ::setpgid(pid, pid);
        track_child_pid(pid);
        std::cout << "Launched '" << cmd << "' (pid=" << pid << ")\n" << std::flush;
    }

    void terminate_spawned_children() {
        std::vector<pid_t> pids;
        {
            std::lock_guard<std::mutex> lock(g_children_mutex);
            pids.swap(g_spawned_pids);
        }

        for (pid_t pid : pids) {
            if (pid > 0) {
                ::kill(-pid, SIGTERM);
                ::kill(pid, SIGTERM);
            }
        }

        for (pid_t pid : pids) {
            if (pid > 0) {
                int status = 0;
                ::waitpid(pid, &status, WNOHANG);
            }
        }
    }
} // namespace nao::app