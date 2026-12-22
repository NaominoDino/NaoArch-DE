// src/app/process_lifecycle.cpp
#include "app/process_lifecycle.hpp"

#include <csignal>
#include <iostream>
#include <mutex>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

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

        const pid_t pid = ::fork();
        if (pid < 0) {
            std::cerr << "Input: fork() failed for command '" << cmd << "'\n";
            return;
        }

        if (pid == 0) {
            ::setpgid(0, 0);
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