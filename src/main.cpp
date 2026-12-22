// src/main.cpp
#include "app/app_controller.hpp"
#include "app/process_lifecycle.hpp"
#include "platform/x11_session.hpp"

#include <atomic>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    nao::app::RuntimeFlags flags;
    flags.argv0 = (argc > 0 && argv != nullptr && argv[0] != nullptr) ? argv[0] : nullptr;
    nao::app::install_signal_handlers(flags);

    int exit_code = 0;
    try {
        nao::app::AppController app(flags);
        exit_code = app.run();
    } catch (const std::exception& ex) {
        std::cerr << "Fatal error: " << ex.what() << "\n" << std::flush;
        exit_code = 1;
    }

    if (flags.reexec_requested.load(std::memory_order_relaxed)) {
        ::setenv("NAO_TARGET_W", std::to_string(flags.reexec_width.load(std::memory_order_relaxed)).c_str(), 1);
        ::setenv("NAO_TARGET_H", std::to_string(flags.reexec_height.load(std::memory_order_relaxed)).c_str(), 1);
        ::setenv("NAO_TARGET_HZ", std::to_string(flags.reexec_hz.load(std::memory_order_relaxed)).c_str(), 1);
        nao::platform::perform_reexec_with_target(
            flags.pending_render_target.load(std::memory_order_relaxed),
            flags.argv0
        );
        return 1;
    }

    return exit_code;
}