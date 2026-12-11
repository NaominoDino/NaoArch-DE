#include "compositor/views/settings_window.hpp"
#include "compositor/window_controller.hpp"
#include "model/shell_layout.hpp"
#include "platform/display.hpp"
#include "platform/input_handler.hpp"
#include "platform/power.hpp"
#include "render/background_renderer.hpp"
#include "render/cursor_renderer.hpp"
#include "render/font_atlas.hpp"
#include "shell/bottom_bar/bottom_bar.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"
#include "shell/layout.hpp"
#include "shell/top_bar.hpp"

#include <GLES2/gl2.h>
#include <linux/input-event-codes.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>
#include <string>
#include <unistd.h>
#include <utility>
#include <vector>

#ifndef NAO_DEFAULT_FONT_PATH
#define NAO_DEFAULT_FONT_PATH "/usr/share/fonts/TTF/DejaVuSans.ttf"
#endif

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

nao::model::Rect compute_settings_bounds(int screen_w, int screen_h, const nao::model::BarMetricsConfig& metrics) noexcept {
    const int win_w = std::min(720, std::max(320, screen_w - 80));
    const int win_h = std::min(460, std::max(240, screen_h - metrics.top_height - metrics.bottom_height - 60));
    return nao::model::Rect{
        (screen_w - win_w) / 2,
        metrics.top_height + 20,
        win_w,
        win_h
    };
}

std::vector<nao::shell::DisplayModeInfo> collect_display_modes(
    const std::vector<nao::interface::DisplayMode>& modes
) {
    std::vector<nao::shell::DisplayModeInfo> out;
    out.reserve(modes.size());
    for (const auto& m : modes) {
        out.push_back(nao::shell::DisplayModeInfo{
            m.width,
            m.height,
            m.refresh_hz
        });
    }
    return out;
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

        nao::shell::TopBarConfig top_bar_cfg{};
        auto bar_cfg = nao::shell::load_bottom_bar_config("config/bottom_bar.toml");

        int screen_w = static_cast<int>(display.width());
        int screen_h = static_cast<int>(display.height());

        nao::model::BarMetricsConfig metrics{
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
            {"firefox", "Firefox", "firefox", "firefox", false},
            {"settings", "Settings", "assets/icons/settings.png", "", false}
        };

        auto layout = layout_engine.compute(screen_w, screen_h, metrics, apps);
        std::string clock = power.format_clock("%H:%M");
        auto bat = power.read_battery();

        std::cout << "NaoArch-DE | Display: " << screen_w << "x" << screen_h
                  << "@" << display.refresh_hz() << "Hz | Clock: " << clock << "\n";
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

        auto font_atlas = std::make_shared<nao::render::FontAtlas>(NAO_DEFAULT_FONT_PATH, 16);
        if (font_atlas->valid()) {
            std::cout << "Loaded font atlas: " << NAO_DEFAULT_FONT_PATH << "\n";
        } else {
            std::cerr << "Font atlas init failed for " << NAO_DEFAULT_FONT_PATH << "\n";
        }

        nao::shell::TopBar top_bar(screen_w, screen_h, top_bar_cfg);
        nao::shell::BottomBar bottom_bar(screen_w, screen_h, apps, bar_cfg);
        nao::render::CursorRenderer cursor(screen_w, screen_h);

        nao::platform::InputHandler input(screen_w, screen_h, "seat0");
        input.set_app_slots(layout.app_slots);

        std::atomic<bool> needs_redraw{false};

        nao::model::Rect settings_bounds = compute_settings_bounds(screen_w, screen_h, metrics);

        std::cout << "[settings] bounds=(" << settings_bounds.x << "," << settings_bounds.y
                  << "," << settings_bounds.w << "," << settings_bounds.h << ")\n" << std::flush;

        nao::shell::DisplaySettingsState display_state{
            display.width(),
            display.height(),
            display.refresh_hz(),
            collect_display_modes(display.available_modes())
        };

        nao::shell::WindowController window_controller(nao::model::Rect{0, 0, screen_w, screen_h});

        auto settings_window_ptr = std::make_unique<nao::shell::SettingsWindow>(
            settings_bounds,
            bar_cfg,
            [&](const nao::shell::BottomBarConfig& updated_cfg) {
                bar_cfg = updated_cfg;
                metrics.bottom_enabled = bar_cfg.enabled;
                metrics.bottom_height = bar_cfg.height;
                metrics.icon_size = bar_cfg.icon_size;
                metrics.spacing = bar_cfg.spacing;

                bottom_bar.set_config(bar_cfg);
                layout = layout_engine.compute(screen_w, screen_h, metrics, apps);
                input.set_app_slots(layout.app_slots);
                needs_redraw.store(true, std::memory_order_relaxed);
            },
            font_atlas,
            display_state,
            [&](const nao::shell::DisplaySettingsState& next_disp) {
                if (!display.set_mode(next_disp.width, next_disp.height, next_disp.refresh_hz)) {
                    std::cerr << "[display] set_mode failed for "
                              << next_disp.width << "x" << next_disp.height
                              << "@" << next_disp.refresh_hz << "Hz\n" << std::flush;
                    return;
                }

                screen_w = static_cast<int>(display.width());
                screen_h = static_cast<int>(display.height());

                top_bar.set_screen_size(screen_w, screen_h);
                top_bar.set_config(top_bar_cfg);
                bottom_bar.set_screen_size(screen_w, screen_h);
                bottom_bar.set_config(bar_cfg);
                cursor.set_screen_size(screen_w, screen_h);

                layout = layout_engine.compute(screen_w, screen_h, metrics, apps);
                input.set_screen_size(screen_w, screen_h);
                input.set_app_slots(layout.app_slots);

                window_controller.set_screen_bounds(nao::model::Rect{0, 0, screen_w, screen_h});
                if (auto* win = window_controller.find_window("settings")) {
                    if (!win->fullscreen()) {
                        settings_bounds = compute_settings_bounds(screen_w, screen_h, metrics);
                        win->set_bounds(settings_bounds);
                        if (auto* sw = dynamic_cast<nao::shell::SettingsWindow*>(win)) {
                            sw->rebuild_layout();
                        }
                    }
                    if (auto* sw = dynamic_cast<nao::shell::SettingsWindow*>(win)) {
                        sw->set_display_state(nao::shell::DisplaySettingsState{
                            display.width(),
                            display.height(),
                            display.refresh_hz(),
                            collect_display_modes(display.available_modes())
                        });
                    }
                }

                std::cout << "[display] applied " << screen_w << "x" << screen_h
                          << "@" << display.refresh_hz() << "Hz\n" << std::flush;
                needs_redraw.store(true, std::memory_order_relaxed);
            },
            top_bar_cfg,
            [&](const nao::shell::TopBarConfig& updated_top_cfg) {
                top_bar_cfg = updated_top_cfg;
                top_bar.set_config(top_bar_cfg);
                needs_redraw.store(true, std::memory_order_relaxed);
            }
        );

        window_controller.add_window(std::move(settings_window_ptr));

        input.set_on_pointer_event([&](const nao::platform::PointerEvent& ev) {
            if (ev.kind == nao::platform::PointerEvent::Kind::Move) {
                const bool popup_open = window_controller.has_any_open_popup();
                if (window_controller.handle_pointer_move(ev.x, ev.y)) {
                    bottom_bar.set_hovered_slot({});
                    needs_redraw.store(true, std::memory_order_relaxed);
                    return;
                }

                if (!popup_open) {
                    const std::string next_hovered = find_hovered_slot_id(layout.app_slots, ev.x, ev.y);
                    if (next_hovered != bottom_bar.hovered_slot()) {
                        bottom_bar.set_hovered_slot(next_hovered);
                    }
                }
                needs_redraw.store(true, std::memory_order_relaxed);
            } else if (ev.kind == nao::platform::PointerEvent::Kind::Press && ev.button == nao::platform::MouseButton::Left) {
                const bool popup_before = window_controller.has_any_open_popup();
                if (window_controller.handle_pointer_press(ev.x, ev.y)) {
                    needs_redraw.store(true, std::memory_order_relaxed);
                } else if (popup_before) {
                    needs_redraw.store(true, std::memory_order_relaxed);
                }
            } else if (ev.kind == nao::platform::PointerEvent::Kind::Release && ev.button == nao::platform::MouseButton::Left) {
                window_controller.handle_pointer_release();
                needs_redraw.store(true, std::memory_order_relaxed);
            }
        });

        input.set_on_slot_click([&](const nao::model::AppSlot& slot) {
            std::cout << "[click] id=" << slot.id
                      << " rect=(" << slot.rect.x << "," << slot.rect.y
                      << "," << slot.rect.w << "," << slot.rect.h << ")"
                      << " ptr=(" << input.pointer().x() << "," << input.pointer().y() << ")\n"
                      << std::flush;

            if (window_controller.contains_any_open_popup(input.pointer().x(), input.pointer().y())) {
                return;
            }
            for (const auto& win : window_controller.windows()) {
                if (win != nullptr && win->contains(input.pointer().x(), input.pointer().y())) {
                    return;
                }
            }

            if (slot.id == "settings") {
                if (auto* win = window_controller.find_window("settings")) {
                    const bool next_visible = !win->visible();
                    if (next_visible) {
                        window_controller.show_window("settings");
                        bottom_bar.set_hovered_slot({});
                    } else {
                        window_controller.hide_window("settings");
                    }
                    needs_redraw.store(true, std::memory_order_relaxed);
                    std::cout << "[settings] visible=" << next_visible << "\n" << std::flush;
                }
                return;
            }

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
            window_controller.draw(screen_w, screen_h);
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