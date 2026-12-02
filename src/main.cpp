#include "model/shell_layout.hpp"
#include "platform/display.hpp"
#include "platform/input_handler.hpp"
#include "platform/power.hpp"
#include "render/background_renderer.hpp"
#include "render/cursor_renderer.hpp"
#include "shell/bottom_bar/bottom_bar.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"
#include "shell/layout.hpp"
#include "shell/top_bar.hpp"

#include <GLES2/gl2.h>
#include <linux/input-event-codes.h>

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>
#include <string>
#include <unistd.h>
#include <vector>

namespace {

std::atomic<bool> g_running{true};
std::atomic<int> g_signal_num{0};

void handle_signal(int sig) noexcept {
    g_signal_num.store(sig, std::memory_order_relaxed);
    g_running.store(false, std::memory_order_relaxed);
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
        ::setsid();
        ::execl("/bin/sh", "sh", "-c", cmd.c_str(), static_cast<char*>(nullptr));
        _exit(127);
    }

    std::cout << "Launched '" << cmd << "' (pid=" << pid << ")\n" << std::flush;
}

std::string find_hovered_slot_id(const std::vector<nao::model::AppSlot>& slots, double px, double py) {
    for (const auto& slot : slots) {
        if (slot.rect.contains(px, py)) {
            return slot.id;
        }
    }
    return {};
}

} // namespace

int main() {
    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);
    std::signal(SIGCHLD, SIG_IGN);

    try {
        nao::platform::DrmDisplay display("/dev/dri/card1");
        nao::platform::SysfsPowerProvider power("BAT0");
        nao::shell::StandardBarLayoutEngine layout_engine;

        const auto bar_cfg = nao::shell::load_bottom_bar_config("config/bottom_bar.toml");

        const int screen_w = static_cast<int>(display.width());
        const int screen_h = static_cast<int>(display.height());

        const nao::model::BarMetricsConfig metrics{
            .top_enabled = true,
            .top_height = 36,
            .bottom_enabled = bar_cfg.enabled,
            .bottom_height = bar_cfg.height,
            .icon_size = bar_cfg.icon_size,
            .spacing = bar_cfg.spacing
        };

        const std::vector<nao::model::AppConfigItem> apps = {
            {"mirror", "Display Mirror", "assets/icons/display.png", "/home/naomi/.local/bin/hdmi-dp-mirror.sh", true},
            {"sysinfo", "System Info", "assets/icons/info.png", "fastfetch", true},
            {"dolphin", "Dolphin", "org.kde.dolphin", "dolphin", false},
            {"firefox", "Firefox", "firefox", "firefox", false}
        };

        const auto layout = layout_engine.compute(screen_w, screen_h, metrics, apps);
        std::string clock = power.format_clock("%H:%M");
        auto bat = power.read_battery();

        std::cout << "NaoArch-DE | Display: " << screen_w << "x" << screen_h
                  << " | Clock: " << clock << "\n";
        if (bat.available) {
            std::cout << "Battery: " << bat.capacity << "% (" << bat.status << ")\n";
        } else {
            std::cout << "Battery: unavailable\n";
        }
        std::cout << "Top bar: " << layout.top_bar.w << "x" << layout.top_bar.h << "\n";
        std::cout << "Bottom bar: " << layout.bottom_bar.w << "x" << layout.bottom_bar.h
                  << " (" << layout.app_slots.size() << " app slots)\n";

        std::unique_ptr<nao::render::BackgroundRenderer> background;
        try {
            background = std::make_unique<nao::render::BackgroundRenderer>("assets/backgrounds/wallpaper.png");
            std::cout << "Loaded wallpaper texture successfully\n";
        } catch (const std::exception& ex) {
            std::cerr << "Wallpaper load failed: " << ex.what() << "\n";
        }

        nao::shell::TopBar top_bar(screen_w, screen_h);
        nao::shell::BottomBar bottom_bar(screen_w, screen_h, apps, bar_cfg);
        nao::render::CursorRenderer cursor(screen_w, screen_h);

        nao::platform::InputHandler input(screen_w, screen_h, "seat0");
        input.set_app_slots(layout.app_slots);

        std::atomic<bool> needs_redraw{false};

        input.set_on_pointer_event([&](const nao::platform::PointerEvent& ev) {
            if (ev.kind == nao::platform::PointerEvent::Kind::Move) {
                const std::string next_hovered = find_hovered_slot_id(layout.app_slots, ev.x, ev.y);
                if (next_hovered != bottom_bar.hovered_slot()) {
                    bottom_bar.set_hovered_slot(next_hovered);
                }
                needs_redraw.store(true, std::memory_order_relaxed);
            }
        });

        input.set_on_slot_click([&apps](const nao::model::AppSlot& slot) {
            std::string cmd = slot.exec;
            std::string label = slot.label;

            for (const auto& app : apps) {
                if (app.id == slot.id) {
                    if (cmd.empty()) {
                        cmd = app.exec;
                    }
                    if (label.empty()) {
                        label = app.label;
                    }
                    break;
                }
            }

            std::cout << "Clicked app slot id=" << slot.id
                      << " label=\"" << label << "\"\n" << std::flush;
            launch_app_command(cmd);
        });

        input.set_on_key_event([](const nao::platform::KeyEvent& ev) {
            if (ev.state == nao::platform::KeyEvent::State::Pressed && ev.keycode == KEY_ESC) {
                std::cout << "Escape pressed, stopping NaoArch-DE\n" << std::flush;
                g_running.store(false, std::memory_order_relaxed);
            }
        });

        auto render_frame = [&]() {
            glClearColor(0.06f, 0.08f, 0.11f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            if (background) {
                background->draw();
            }
            top_bar.draw(layout.top_bar, clock, bat);
            bottom_bar.draw(layout.bottom_bar, layout.app_slots);
            cursor.draw(input.pointer().x(), input.pointer().y());
            display.present_frame();
        };

        std::cout << "[frame] before draw & present_frame\n" << std::flush;
        render_frame();
        std::cout << "[frame] after present_frame\n" << std::flush;

        using clock_type = std::chrono::steady_clock;
        auto last_status_poll = clock_type::now();

        while (g_running.load(std::memory_order_relaxed)) {
            input.poll_and_dispatch(16);

            if (needs_redraw.exchange(false, std::memory_order_relaxed)) {
                render_frame();
            }

            const auto now = clock_type::now();
            if (now - last_status_poll >= std::chrono::seconds(1)) {
                last_status_poll = now;
                const auto next_clock = power.format_clock("%H:%M");
                const auto next_bat = power.read_battery();
                if (next_clock != clock || next_bat.capacity != bat.capacity || next_bat.status != bat.status) {
                    clock = next_clock;
                    bat = next_bat;
                    render_frame();
                }
            }
        }

        const int sig = g_signal_num.load(std::memory_order_relaxed);
        if (sig != 0) {
            std::cout << "Exiting on signal " << sig << "\n" << std::flush;
        } else {
            std::cout << "Exiting loop cleanly\n" << std::flush;
        }

        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Fatal error: " << ex.what() << "\n" << std::flush;
        return 1;
    }
}