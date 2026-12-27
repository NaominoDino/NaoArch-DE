#pragma once

#include "interface/i_target_user.hpp"
#include "platform/x11_session.hpp"

#include <atomic>
#include <cstdint>
#include <string>

namespace nao::app {
    struct RuntimeFlags {
        std::atomic<bool> running{true};
        std::atomic<int> signal_num{0};
        std::atomic<bool> reexec_requested{false};
        std::atomic<nao::shell::RenderTargetBackend> pending_render_target{
            nao::shell::RenderTargetBackend::X11
        };
        std::atomic<uint32_t> reexec_width{1280};
        std::atomic<uint32_t> reexec_height{720};
        std::atomic<uint32_t> reexec_hz{60};
        const char* argv0 = nullptr;
    };

    void install_signal_handlers(RuntimeFlags& flags) noexcept;
    void launch_app_command(const std::string& cmd);
    void terminate_spawned_children();
} // namespace nao::app