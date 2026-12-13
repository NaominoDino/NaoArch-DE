#include "compositor/views/settings_window.hpp"
#include "compositor/window_controller.hpp"
#include "compositor/window_priority.hpp"
#include "model/shell_layout.hpp"
#include "platform/display.hpp"
#include "platform/input_handler.hpp"
#include "platform/power.hpp"
#include "platform/x11_display.hpp"
#include "platform/x11_event_poller.hpp"
#include "platform/x11_session.hpp"
#include "render/background_renderer.hpp"
#include "render/cursor_renderer.hpp"
#include "render/font_atlas.hpp"
#include "shell/bottom_bar/bottom_bar.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"
#include "shell/layout.hpp"
#include "shell/shortcuts_config.hpp"
#include "shell/top_bar.hpp"

#include <GLES2/gl2.h>
#include <X11/keysym.h>
#include <linux/input-event-codes.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <csignal>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <utility>
#include <vector>

#ifndef NAO_DEFAULT_FONT_PATH
#define NAO_DEFAULT_FONT_PATH "/usr/share/fonts/TTF/DejaVuSans.ttf"
#endif

namespace {

std::atomic<bool> g_running{true};
std::atomic<int> g_signal_num{0};
std::atomic<bool> g_reexec_requested{false};
std::atomic<nao::shell::RenderTargetBackend> g_pending_render_target{
    nao::shell::RenderTargetBackend::X11
};
std::atomic<uint32_t> g_reexec_width{1280};
std::atomic<uint32_t> g_reexec_height{720};
std::atomic<uint32_t> g_reexec_hz{60};
const char* g_argv0 = nullptr;

std::mutex g_children_mutex;
std::vector<pid_t> g_spawned_pids;

void handle_signal(int sig) noexcept {
    g_signal_num.store(sig, std::memory_order_relaxed);
    g_running.store(false, std::memory_order_relaxed);
}

void handle_sigchld(int /*sig*/) noexcept {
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

bool contains_case_insensitive(std::string_view haystack, std::string_view needle) noexcept {
    if (needle.empty() || haystack.size() < needle.size()) {
        return false;
    }
    const auto it = std::search(
        haystack.begin(),
        haystack.end(),
        needle.begin(),
        needle.end(),
        [](unsigned char a, unsigned char b) {
            return std::tolower(a) == std::tolower(b);
        }
    );
    return it != haystack.end();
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
    const int top_h = metrics.top_enabled ? metrics.top_height : 0;
    const int bottom_h = metrics.bottom_enabled ? metrics.bottom_height : 0;
    const int win_w = std::min(720, std::max(320, screen_w - 80));
    const int win_h = std::min(460, std::max(240, screen_h - top_h - bottom_h - 60));
    return nao::model::Rect{
        (screen_w - win_w) / 2,
        top_h + 20,
        win_w,
        win_h
    };
}

void sync_window_work_area(
    nao::shell::WindowController& window_controller,
    const nao::model::ShellLayout& layout,
    const nao::model::BarMetricsConfig& metrics
) noexcept {
    const int top_reserve = metrics.top_enabled ? layout.top_bar.h : 0;
    const int bottom_reserve = metrics.bottom_enabled ? layout.bottom_bar.h : 0;
    window_controller.set_bar_reserves(top_reserve, bottom_reserve);
}

uint32_t read_env_u32(const char* name, uint32_t fallback) noexcept {
    const char* raw = std::getenv(name);
    if (raw == nullptr || raw[0] == '\0') {
        return fallback;
    }
    char* end = nullptr;
    const unsigned long val = std::strtoul(raw, &end, 10);
    if (end == raw || *end != '\0' || val == 0) {
        return fallback;
    }
    return static_cast<uint32_t>(val);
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

uint32_t evdev_keycode_to_keysym(uint32_t keycode) noexcept {
    switch (keycode) {
        case KEY_ENTER:
            return XK_Return;
        case KEY_F4:
            return XK_F4;
        default:
            return NoSymbol;
    }
}

} // namespace

int main(int argc, char** argv) {
    g_argv0 = (argc > 0 && argv != nullptr && argv[0] != nullptr) ? argv[0] : nullptr;

    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);
    std::signal(SIGCHLD, handle_sigchld);

    try {
        const bool use_x11 = nao::platform::should_use_x11_backend();
        const uint32_t init_w = read_env_u32("NAO_TARGET_W", 1280);
        const uint32_t init_h = read_env_u32("NAO_TARGET_H", 720);
        const uint32_t init_hz = read_env_u32("NAO_TARGET_HZ", 60);

        std::unique_ptr<nao::interface::IDisplay> display_ptr;
        if (use_x11) {
            const char* env_display = std::getenv("DISPLAY");

            display_ptr = std::make_unique<nao::platform::X11Display>(
                init_w,
                init_h,
                init_hz,
                "NaoArch-DE (X11)",
                env_display
            );
        } else {
            display_ptr = std::make_unique<nao::platform::DrmDisplay>("/dev/dri/card1");
        }

        nao::interface::IDisplay& display = *display_ptr;
        nao::platform::SysfsPowerProvider power("BAT0");
        nao::shell::StandardBarLayoutEngine layout_engine;

        nao::shell::TopBarConfig top_bar_cfg{};
        auto bar_cfg = nao::shell::load_bottom_bar_config("config/bottom_bar.toml");
        auto shortcuts_cfg = nao::shell::load_shortcuts_config("config/shortcuts.toml");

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

        std::cout << "NaoArch-DE (" << (use_x11 ? "X11" : "DRM/KMS") << ") | Display: "
                  << screen_w << "x" << screen_h << "@" << display.refresh_hz()
                  << "Hz | Clock: " << clock << "\n";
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

        double pointer_x = static_cast<double>(screen_w) / 2.0;
        double pointer_y = static_cast<double>(screen_h) / 2.0;

        std::unique_ptr<nao::platform::InputHandler> drm_input;
        std::unique_ptr<nao::platform::X11EventPoller> x11_poller;

        std::atomic<bool> needs_redraw{true};
        bool left_alt_down = false;
        bool right_alt_down = false;

        nao::model::Rect settings_bounds = compute_settings_bounds(screen_w, screen_h, metrics);

        std::cout << "[settings] bounds=(" << settings_bounds.x << "," << settings_bounds.y
                  << "," << settings_bounds.w << "," << settings_bounds.h << ")\n" << std::flush;

        const nao::shell::RenderTargetBackend active_target =
            use_x11 ? nao::shell::RenderTargetBackend::X11 : nao::shell::RenderTargetBackend::DrmKms;

        nao::shell::DisplaySettingsState display_state{
            display.width(),
            display.height(),
            display.refresh_hz(),
            collect_display_modes(display.available_modes()),
            active_target
        };
        g_pending_render_target.store(display_state.render_target, std::memory_order_relaxed);
        g_reexec_width.store(display.width(), std::memory_order_relaxed);
        g_reexec_height.store(display.height(), std::memory_order_relaxed);
        g_reexec_hz.store(display.refresh_hz(), std::memory_order_relaxed);

        nao::shell::WindowController window_controller(nao::model::Rect{0, 0, screen_w, screen_h});
        sync_window_work_area(window_controller, layout, metrics);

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
                sync_window_work_area(window_controller, layout, metrics);
                if (drm_input != nullptr) {
                    drm_input->set_app_slots(layout.app_slots);
                }
                needs_redraw.store(true, std::memory_order_relaxed);
            },
            font_atlas,
            display_state,
            [&](const nao::shell::DisplaySettingsState& next_disp) {
                if (next_disp.render_target != active_target) {
                    const uint32_t target_w = next_disp.width > 0 ? next_disp.width : display.width();
                    const uint32_t target_h = next_disp.height > 0 ? next_disp.height : display.height();
                    const uint32_t target_hz = next_disp.refresh_hz > 0 ? next_disp.refresh_hz : display.refresh_hz();
                    g_reexec_width.store(target_w, std::memory_order_relaxed);
                    g_reexec_height.store(target_h, std::memory_order_relaxed);
                    g_reexec_hz.store(target_hz, std::memory_order_relaxed);
                    g_pending_render_target.store(next_disp.render_target, std::memory_order_relaxed);
                    g_reexec_requested.store(true, std::memory_order_relaxed);
                    g_running.store(false, std::memory_order_relaxed);
                    needs_redraw.store(true, std::memory_order_relaxed);
                    return;
                }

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
                if (drm_input != nullptr) {
                    drm_input->set_screen_size(screen_w, screen_h);
                    drm_input->set_app_slots(layout.app_slots);
                }

                window_controller.set_screen_bounds(nao::model::Rect{0, 0, screen_w, screen_h});
                sync_window_work_area(window_controller, layout, metrics);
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
                            collect_display_modes(display.available_modes()),
                            next_disp.render_target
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
                layout = layout_engine.compute(screen_w, screen_h, metrics, apps);
                sync_window_work_area(window_controller, layout, metrics);
                needs_redraw.store(true, std::memory_order_relaxed);
            }
        );

        window_controller.add_window(std::move(settings_window_ptr));
        sync_window_work_area(window_controller, layout, metrics);

        bottom_bar.set_window_restore_resolver([&](const nao::model::AppSlot& slot) -> std::string {
            for (const auto& win : window_controller.windows()) {
                if (win == nullptr) {
                    continue;
                }
                if (win->id() == slot.id ||
                    contains_case_insensitive(win->id(), slot.id) ||
                    contains_case_insensitive(win->title(), slot.label) ||
                    contains_case_insensitive(win->title(), slot.id)) {
                    return win->id();
                }
            }
            return {};
        });

        bottom_bar.set_window_restore_executor([&](const std::string& win_id) -> bool {
            if (auto* win = window_controller.find_window(win_id)) {
                if (win->minimized() || !win->visible()) {
                    window_controller.show_window(win_id);
                } else {
                    window_controller.focus_window(win_id);
                }
                bottom_bar.set_hovered_slot({});
                needs_redraw.store(true, std::memory_order_relaxed);
                return true;
            }
            return false;
        });

        bottom_bar.set_launch_command_executor([&](const std::string& cmd) {
            launch_app_command(cmd);
        });

        auto handle_slot_click = [&](const nao::model::AppSlot& slot, double px, double py) {
            std::cout << "[click] id=" << slot.id
                      << " rect=(" << slot.rect.x << "," << slot.rect.y
                      << "," << slot.rect.w << "," << slot.rect.h << ")"
                      << " ptr=(" << px << "," << py << ")\n"
                      << std::flush;

            if (window_controller.contains_any_open_popup(px, py)) {
                return;
            }
            for (const auto& win : window_controller.windows()) {
                if (win != nullptr && win->contains(px, py)) {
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

            const auto action = bottom_bar.handle_slot_click(layout.app_slots, px, py);
            if (action.restored_existing) {
                std::cout << "[window] restored existing window id=" << action.restored_window_id
                          << "\n" << std::flush;
                needs_redraw.store(true, std::memory_order_relaxed);
                return;
            }

            std::string cmd = !action.launch_command.empty() ? action.launch_command : slot.exec;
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
        };

        if (use_x11) {
            auto* x11_disp = dynamic_cast<nao::platform::X11Display*>(&display);
            if (x11_disp != nullptr) {
                x11_poller = std::make_unique<nao::platform::X11EventPoller>(
                    *x11_disp,
                    screen_w,
                    screen_h,
                    font_atlas
                );
            }
        } else {
            drm_input = std::make_unique<nao::platform::InputHandler>(screen_w, screen_h, "seat0");
            drm_input->set_app_slots(layout.app_slots);

            drm_input->set_on_pointer_event([&](const nao::platform::PointerEvent& ev) {
                pointer_x = ev.x;
                pointer_y = ev.y;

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

            drm_input->set_on_slot_click([&](const nao::model::AppSlot& slot) {
                handle_slot_click(slot, drm_input->pointer().x(), drm_input->pointer().y());
            });

            drm_input->set_on_key_event([&](const nao::platform::KeyEvent& ev) {
                const bool pressed = (ev.state == nao::platform::KeyEvent::State::Pressed);
                const bool released = (ev.state == nao::platform::KeyEvent::State::Released);
                if (ev.keycode == KEY_LEFTALT) {
                    if (pressed) {
                        left_alt_down = true;
                    } else if (released) {
                        left_alt_down = false;
                    }
                } else if (ev.keycode == KEY_RIGHTALT) {
                    if (pressed) {
                        right_alt_down = true;
                    } else if (released) {
                        right_alt_down = false;
                    }
                }

                if (pressed) {
                    const uint32_t ks = evdev_keycode_to_keysym(ev.keycode);
                    if (ks != NoSymbol &&
                        nao::shell::handle_shortcut_key(
                            window_controller,
                            shortcuts_cfg,
                            ks,
                            left_alt_down || right_alt_down
                        )) {
                        needs_redraw.store(true, std::memory_order_relaxed);
                        return;
                    }
                    if (ev.keycode == KEY_ESC) {
                        std::cout << "Escape pressed, stopping NaoArch-DE\n" << std::flush;
                        g_running.store(false, std::memory_order_relaxed);
                    }
                }
            });
        }

        auto render_frame = [&]() {
            glClearColor(0.06f, 0.08f, 0.11f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            if (background) {
                background->draw();
            }
            top_bar.draw(layout.top_bar, clock, bat);
            bottom_bar.draw(layout.bottom_bar, layout.app_slots);
            window_controller.draw(screen_w, screen_h);
            cursor.draw(pointer_x, pointer_y);
            display.present_frame();
        };

        std::cout << "[frame] before draw & present_frame\n" << std::flush;
        render_frame();
        std::cout << "[frame] after present_frame\n" << std::flush;

        using clock_type = std::chrono::steady_clock;
        auto last_status_poll = clock_type::now();

        nao::platform::X11PollerCallbacks x11_callbacks{
            [&](const nao::model::AppSlot& slot) {
                handle_slot_click(slot, pointer_x, pointer_y);
            },
            [&](const std::string& cmd) {
                launch_app_command(cmd);
            },
            [&]() {
                std::cout << "Escape pressed, stopping NaoArch-DE\n" << std::flush;
                g_running.store(false, std::memory_order_relaxed);
            },
            [&](uint32_t keysym, bool alt_pressed) -> bool {
                return nao::shell::handle_shortcut_key(window_controller, shortcuts_cfg, keysym, alt_pressed);
            }
        };

        while (g_running.load(std::memory_order_relaxed)) {
            if (x11_poller != nullptr) {
                const int prev_w = screen_w;
                const int prev_h = screen_h;
                x11_poller->poll_events(
                    window_controller,
                    bottom_bar,
                    layout.app_slots,
                    pointer_x,
                    pointer_y,
                    needs_redraw,
                    g_running,
                    x11_callbacks
                );
                if (screen_w != prev_w || screen_h != prev_h) {
                    top_bar.set_screen_size(screen_w, screen_h);
                    top_bar.set_config(top_bar_cfg);
                    bottom_bar.set_screen_size(screen_w, screen_h);
                    bottom_bar.set_config(bar_cfg);
                    cursor.set_screen_size(screen_w, screen_h);
                    layout = layout_engine.compute(screen_w, screen_h, metrics, apps);
                    window_controller.set_screen_bounds(nao::model::Rect{0, 0, screen_w, screen_h});
                    sync_window_work_area(window_controller, layout, metrics);
                    if (auto* win = window_controller.find_window("settings")) {
                        if (!win->fullscreen()) {
                            settings_bounds = compute_settings_bounds(screen_w, screen_h, metrics);
                            win->set_bounds(settings_bounds);
                            if (auto* sw = dynamic_cast<nao::shell::SettingsWindow*>(win)) {
                                sw->rebuild_layout();
                            }
                        }
                    }
                }
            } else if (drm_input != nullptr) {
                drm_input->poll_and_dispatch(16);
            }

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

        terminate_spawned_children();
        if (use_x11) {
            nao::platform::cleanup_x11_session();
        }

        const int sig = g_signal_num.load(std::memory_order_relaxed);
        if (sig != 0) {
            std::cout << "Exiting on signal " << sig << "\n" << std::flush;
        } else {
            std::cout << "Exiting loop cleanly\n" << std::flush;
        }
    } catch (const std::exception& ex) {
        std::cerr << "Fatal error: " << ex.what() << "\n" << std::flush;
        return 1;
    }

    if (g_reexec_requested.load(std::memory_order_relaxed)) {
        ::setenv("NAO_TARGET_W", std::to_string(g_reexec_width.load(std::memory_order_relaxed)).c_str(), 1);
        ::setenv("NAO_TARGET_H", std::to_string(g_reexec_height.load(std::memory_order_relaxed)).c_str(), 1);
        ::setenv("NAO_TARGET_HZ", std::to_string(g_reexec_hz.load(std::memory_order_relaxed)).c_str(), 1);
        nao::platform::perform_reexec_with_target(
            g_pending_render_target.load(std::memory_order_relaxed),
            g_argv0
        );
        return 1;
    }

    return 0;
}