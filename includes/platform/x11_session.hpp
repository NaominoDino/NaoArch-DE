// includes/platform/x11_session.hpp
#pragma once

#include "compositor/views/settings_window.hpp"

#include <string>

namespace nao::platform {
    bool should_use_x11_backend() noexcept;
    std::string resolve_x11_display_for_reexec();
    std::string resolve_xauthority_for_reexec();
    void perform_reexec_with_target(nao::shell::RenderTargetBackend target, const char* argv0);
    void cleanup_x11_session() noexcept;
} // namespace nao::platform