// src/app/app_controller.cpp
#include "app/app_controller.hpp"
#include "app/shell_config.hpp"
#include "compositor/window_priority.hpp"
#include "platform/display.hpp"
#include "platform/x11_display.hpp"
#include "platform/x11_session.hpp"
#include "platform/x11_external_window.hpp"
#include "shell/external_app_watcher.hpp"

#include <GLES2/gl2.h>
#include <X11/keysym.h>
#include <linux/input-event-codes.h>

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <utility>

#ifndef NAO_DEFAULT_FONT_PATH
#define NAO_DEFAULT_FONT_PATH "/usr/share/fonts/TTF/DejaVuSans.ttf"
#endif

namespace nao::app {
    namespace {
        std::string find_hovered_slot_id(
            const std::vector<nao::model::AppSlot>& slots,
            double px,
            double py
        ) {
            for (const auto& slot : slots) {
                if (slot.rect.contains(px, py)) {
                    return slot.id;
                }
            }
            return {};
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

        nao::render::CursorStyle cursor_style_for_resize_edges(uint32_t edges) noexcept {
            const bool h = (edges & (nao::shell::WindowResizeLeft | nao::shell::WindowResizeRight)) != 0;
            const bool v = (edges & (nao::shell::WindowResizeTop | nao::shell::WindowResizeBottom)) != 0;
            if (h && v) {
                const bool nw_se =
                    ((edges & nao::shell::WindowResizeLeft) && (edges & nao::shell::WindowResizeTop)) ||
                    ((edges & nao::shell::WindowResizeRight) && (edges & nao::shell::WindowResizeBottom));
                return nw_se ? nao::render::CursorStyle::ResizeDiagonalNWSE
                             : nao::render::CursorStyle::ResizeDiagonalNESW;
            }
            if (h) {
                return nao::render::CursorStyle::ResizeHorizontal;
            }
            if (v) {
                return nao::render::CursorStyle::ResizeVertical;
            }
            return nao::render::CursorStyle::Arrow;
        }
    } // namespace

    AppController::AppController(RuntimeFlags& flags)
        : flags_(flags) {
        use_x11_ = nao::platform::should_use_x11_backend();
        active_target_ = use_x11_
            ? nao::shell::RenderTargetBackend::X11
            : nao::shell::RenderTargetBackend::DrmKms;

        const uint32_t init_w = read_env_u32("NAO_TARGET_W", 1280);
        const uint32_t init_h = read_env_u32("NAO_TARGET_H", 720);
        const uint32_t init_hz = read_env_u32("NAO_TARGET_HZ", 60);

        const char* env_display = std::getenv("DISPLAY");
        if (use_x11_) {
            display_ = std::make_unique<nao::platform::X11Display>(
                init_w,
                init_h,
                init_hz,
                "NaoArch-DE (X11)",
                env_display
            );
        } else {
            display_ = std::make_unique<nao::platform::DrmDisplay>("/dev/dri/card1");
        }

        top_bar_cfg_ = nao::shell::TopBarConfig{};
        bar_cfg_ = nao::shell::load_bottom_bar_config("config/bottom_bar.toml");
        shortcuts_cfg_ = nao::shell::load_shortcuts_config("config/shortcuts.toml");

        screen_w_ = static_cast<int>(display_->width());
        screen_h_ = static_cast<int>(display_->height());

        metrics_ = nao::model::BarMetricsConfig{
            .top_enabled = true,
            .top_height = 36,
            .bottom_enabled = bar_cfg_.enabled,
            .bottom_height = bar_cfg_.height,
            .icon_size = bar_cfg_.icon_size,
            .spacing = bar_cfg_.spacing
        };

        apps_ = default_apps();
        app_entries_.reserve(apps_.size());
        for (const auto& app : apps_) {
            app_exec_enabled_[app.id] = true;
            app_entries_.push_back(nao::shell::AppEntryConfig{
                app.id,
                app.label,
                app.exec,
                app.icon,
                true
            });
        }

        layout_ = layout_engine_.compute(screen_w_, screen_h_, metrics_, apps_);
        clock_ = power_.format_clock("%H:%M");
        bat_ = power_.read_battery();

        std::cout << "NaoArch-DE (" << (use_x11_ ? "X11" : "DRM/KMS") << ") | Display: "
                << screen_w_ << "x" << screen_h_ << "@" << display_->refresh_hz()
                << "Hz | Clock: " << clock_ << "\n";
        if (bat_.available) {
            std::cout << "Battery: " << bat_.capacity << "% (" << bat_.status << ")\n";
        } else {
            std::cout << "Battery: unavailable\n";
        }
        std::cout << "Top bar: " << layout_.top_bar.w << "x" << layout_.top_bar.h << "\n";
        std::cout << "Bottom bar: " << layout_.bottom_bar.w << "x" << layout_.bottom_bar.h
                << " (" << layout_.app_slots.size() << " app slots)\n";

        try {
            background_ = std::make_unique<nao::render::BackgroundRenderer>("assets/backgrounds/wallpaper.png");
            std::cout << "Loaded wallpaper texture successfully\n";
        } catch (const std::exception& ex) {
            std::cerr << "Wallpaper load failed: " << ex.what() << "\n";
        }

        font_atlas_ = std::make_shared<nao::render::FontAtlas>(NAO_DEFAULT_FONT_PATH, 16);
        if (font_atlas_->valid()) {
            std::cout << "Loaded font atlas: " << NAO_DEFAULT_FONT_PATH << "\n";
        } else {
            std::cerr << "Font atlas init failed for " << NAO_DEFAULT_FONT_PATH << "\n";
        }

        top_bar_ = std::make_unique<nao::shell::TopBar>(screen_w_, screen_h_, top_bar_cfg_);
        bottom_bar_ = std::make_unique<nao::shell::BottomBar>(screen_w_, screen_h_, apps_, bar_cfg_);
        cursor_ = std::make_unique<nao::render::CursorRenderer>(screen_w_, screen_h_);

        if (use_x11_ && env_display != nullptr && env_display[0] != '\0') {
            external_watcher_.set_x11_display_name(env_display);
        }
        external_watcher_.set_on_event([this](const nao::shell::ExternalAppEvent& ev) {
            if (ev.kind == nao::shell::ExternalAppEvent::Kind::Opened) {
                upsert_top_bar_tray_item(nao::shell::TopBarTrayItem{
                    ev.app.id,
                    ev.app.display_name,
                    0,
                    0.16f,
                    0.34f,
                    0.56f,
                    true
                });
            } else {
                remove_top_bar_tray_item(ev.app.id);
            }
        });
        external_watcher_.poll();

        pointer_x_ = static_cast<double>(screen_w_) / 2.0;
        pointer_y_ = static_cast<double>(screen_h_) / 2.0;

        settings_bounds_ = compute_settings_bounds(screen_w_, screen_h_, metrics_);
        std::cout << "[settings] bounds=(" << settings_bounds_.x << "," << settings_bounds_.y
                << "," << settings_bounds_.w << "," << settings_bounds_.h << ")\n" << std::flush;

        nao::shell::DisplaySettingsState display_state{
            display_->width(),
            display_->height(),
            display_->refresh_hz(),
            collect_display_modes(display_->available_modes()),
            active_target_
        };
        flags_.pending_render_target.store(display_state.render_target, std::memory_order_relaxed);
        flags_.reexec_width.store(display_->width(), std::memory_order_relaxed);
        flags_.reexec_height.store(display_->height(), std::memory_order_relaxed);
        flags_.reexec_hz.store(display_->refresh_hz(), std::memory_order_relaxed);

        window_controller_ = nao::shell::WindowController(nao::model::Rect{0, 0, screen_w_, screen_h_});

        auto settings_window_ptr = std::make_unique<nao::shell::SettingsWindow>(
            settings_bounds_,
            bar_cfg_,
            [this](const nao::shell::BottomBarConfig& updated_cfg) {
                bar_cfg_ = updated_cfg;
                metrics_.bottom_enabled = bar_cfg_.enabled;
                metrics_.bottom_height = bar_cfg_.height;
                metrics_.icon_size = bar_cfg_.icon_size;
                metrics_.spacing = bar_cfg_.spacing;

                bottom_bar_->set_config(bar_cfg_);
                rebuild_taskbar_layout();
                needs_redraw_.store(true, std::memory_order_relaxed);
            },
            font_atlas_,
            display_state,
            [this](const nao::shell::DisplaySettingsState& next_disp) {
                if (next_disp.render_target != active_target_) {
                    const uint32_t target_w = next_disp.width > 0 ? next_disp.width : display_->width();
                    const uint32_t target_h = next_disp.height > 0 ? next_disp.height : display_->height();
                    const uint32_t target_hz = next_disp.refresh_hz > 0 ? next_disp.refresh_hz : display_->refresh_hz();
                    flags_.reexec_width.store(target_w, std::memory_order_relaxed);
                    flags_.reexec_height.store(target_h, std::memory_order_relaxed);
                    flags_.reexec_hz.store(target_hz, std::memory_order_relaxed);
                    flags_.pending_render_target.store(next_disp.render_target, std::memory_order_relaxed);
                    flags_.reexec_requested.store(true, std::memory_order_relaxed);
                    flags_.running.store(false, std::memory_order_relaxed);
                    needs_redraw_.store(true, std::memory_order_relaxed);
                    return;
                }

                if (!display_->set_mode(next_disp.width, next_disp.height, next_disp.refresh_hz)) {
                    std::cerr << "[display] set_mode failed for "
                            << next_disp.width << "x" << next_disp.height
                            << "@" << next_disp.refresh_hz << "Hz\n" << std::flush;
                    return;
                }

                screen_w_ = static_cast<int>(display_->width());
                screen_h_ = static_cast<int>(display_->height());
                apply_screen_metrics(true);

                if (auto* win = window_controller_.find_window("settings")) {
                    if (auto* sw = dynamic_cast<nao::shell::SettingsWindow*>(win)) {
                        sw->set_display_state(nao::shell::DisplaySettingsState{
                            display_->width(),
                            display_->height(),
                            display_->refresh_hz(),
                            collect_display_modes(display_->available_modes()),
                            next_disp.render_target
                        });
                    }
                }

                std::cout << "[display] applied " << screen_w_ << "x" << screen_h_
                        << "@" << display_->refresh_hz() << "Hz\n" << std::flush;
                needs_redraw_.store(true, std::memory_order_relaxed);
            },
            top_bar_cfg_,
            [this](const nao::shell::TopBarConfig& updated_top_cfg) {
                top_bar_cfg_ = updated_top_cfg;
                top_bar_->set_config(top_bar_cfg_);
                rebuild_taskbar_layout();
                needs_redraw_.store(true, std::memory_order_relaxed);
            },
            app_entries_,
            [this](const std::vector<nao::shell::AppEntryConfig>& updated) {
                sync_apps_from_entries(updated);
            }
        );

        window_controller_.add_window(std::move(settings_window_ptr));
        rebuild_taskbar_layout();

        window_controller_.set_on_focus_changed([this](nao::shell::Window* focused) {
            if (!use_x11_) {
                return;
            }
            if (auto* ext = dynamic_cast<nao::shell::X11ExternalWindow*>(focused)) {
                ext->focus_client();
                return;
            }
            if (auto* x11_disp = dynamic_cast<nao::platform::X11Display*>(display_.get())) {
                ::Display* dpy = x11_disp->x_display();
                const ::Window win = x11_disp->x_window();
                if (dpy != nullptr && win != 0 && !x11_disp->io_error_occurred()) {
                    ::XSetInputFocus(dpy, win, RevertToParent, CurrentTime);
                    ::XFlush(dpy);
                }
            }
        });

        bottom_bar_->set_window_restore_resolver([this](const nao::model::AppSlot& slot) -> std::string {
            for (const auto& win : window_controller_.windows()) {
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

        bottom_bar_->set_window_restore_executor([this](const std::string& win_id) -> bool {
            if (auto* win = window_controller_.find_window(win_id)) {
                if (win->minimized() || !win->visible()) {
                    window_controller_.show_window(win_id);
                } else {
                    window_controller_.focus_window(win_id);
                }
                bottom_bar_->set_hovered_slot({});
                rebuild_taskbar_layout();
                needs_redraw_.store(true, std::memory_order_relaxed);
                return true;
            }
            return false;
        });

        bottom_bar_->set_launch_command_executor([this](const std::string& cmd) {
            const std::string hovered = bottom_bar_->hovered_slot();
            if (!hovered.empty()) {
                const auto it = app_exec_enabled_.find(hovered);
                if (it != app_exec_enabled_.end() && !it->second) {
                    std::cout << "[apps] execution disabled for id=" << hovered << "\n" << std::flush;
                    return;
                }
            }
            launch_app_command(cmd);
        });

        if (use_x11_) {
            auto* x11_disp = dynamic_cast<nao::platform::X11Display*>(display_.get());
            if (x11_disp != nullptr) {
                x11_poller_ = std::make_unique<nao::platform::X11EventPoller>(
                    *x11_disp,
                    screen_w_,
                    screen_h_,
                    font_atlas_
                );
            }
        } else {
            wire_drm_input();
        }
    }

    void AppController::upsert_top_bar_tray_item(const nao::shell::TopBarTrayItem& item) {
        if (!top_bar_) {
            return;
        }
        top_bar_->upsert_tray_item(item);
        needs_redraw_.store(true, std::memory_order_relaxed);
    }

    void AppController::remove_top_bar_tray_item(const std::string& id) {
        if (!top_bar_) {
            return;
        }
        top_bar_->remove_tray_item(id);
        needs_redraw_.store(true, std::memory_order_relaxed);
    }

    void AppController::sync_apps_from_entries(const std::vector<nao::shell::AppEntryConfig>& updated) {
        app_entries_ = updated;
        app_exec_enabled_.clear();

        std::vector<nao::model::AppConfigItem> next_apps;
        next_apps.reserve(updated.size());

        for (const auto& entry : updated) {
            app_exec_enabled_[entry.id] = entry.execution;

            auto it = std::find_if(
                apps_.begin(),
                apps_.end(),
                [&](const nao::model::AppConfigItem& app) { return app.id == entry.id; }
            );

            if (it != apps_.end()) {
                nao::model::AppConfigItem kept = *it;
                kept.label = entry.label;
                kept.exec = entry.exec;
                if (!entry.icon.empty()) {
                    kept.icon = entry.icon;
                }
                next_apps.push_back(std::move(kept));
            } else {
                nao::model::AppConfigItem added{};
                added.id = entry.id;
                added.label = entry.label;
                added.exec = entry.exec;
                added.icon = entry.icon;
                next_apps.push_back(std::move(added));
            }
        }

        apps_ = std::move(next_apps);
        bottom_bar_->set_apps(apps_);
        rebuild_taskbar_layout();
        needs_redraw_.store(true, std::memory_order_relaxed);
    }

    void AppController::rebuild_taskbar_layout() {
        layout_ = layout_engine_.compute(screen_w_, screen_h_, metrics_, apps_);

        int next_x = layout_.bottom_bar.x + layout_.bottom_bar.w - metrics_.icon_size - metrics_.spacing;
        const int slot_y = layout_.bottom_bar.y + std::max(0, (layout_.bottom_bar.h - metrics_.icon_size) / 2);

        for (const auto& win : window_controller_.windows()) {
            if (win == nullptr || win->id() == "settings") {
                continue;
            }
            if (!win->visible() && !win->minimized()) {
                continue;
            }
            const bool already_in_slots = std::any_of(
                layout_.app_slots.begin(),
                layout_.app_slots.end(),
                [&](const nao::model::AppSlot& s) { return s.id == win->id(); }
            );
            if (already_in_slots) {
                continue;
            }
            nao::model::AppSlot win_slot{};
            win_slot.id = win->id();
            win_slot.label = win->title();
            win_slot.exec = {};
            win_slot.rect = nao::model::Rect{next_x, slot_y, metrics_.icon_size, metrics_.icon_size};
            layout_.app_slots.push_back(std::move(win_slot));
            next_x -= (metrics_.icon_size + metrics_.spacing);
        }

        sync_window_work_area(window_controller_, layout_, metrics_);
        if (drm_input_ != nullptr) {
            drm_input_->set_app_slots(layout_.app_slots);
        }
    }

    void AppController::apply_screen_metrics(bool rebuild_settings) {
        top_bar_->set_screen_size(screen_w_, screen_h_);
        top_bar_->set_config(top_bar_cfg_);
        bottom_bar_->set_screen_size(screen_w_, screen_h_);
        bottom_bar_->set_config(bar_cfg_);
        cursor_->set_screen_size(screen_w_, screen_h_);

        if (drm_input_ != nullptr) {
            drm_input_->set_screen_size(screen_w_, screen_h_);
        }

        window_controller_.set_screen_bounds(nao::model::Rect{0, 0, screen_w_, screen_h_});
        rebuild_taskbar_layout();

        if (!rebuild_settings) {
            return;
        }

        if (auto* win = window_controller_.find_window("settings")) {
            if (!win->fullscreen()) {
                settings_bounds_ = compute_settings_bounds(screen_w_, screen_h_, metrics_);
                win->set_bounds(settings_bounds_);
                if (auto* sw = dynamic_cast<nao::shell::SettingsWindow*>(win)) {
                    sw->rebuild_layout();
                }
            }
        }
    }

    void AppController::open_taskbar_context_menu(const nao::model::AppSlot& slot) {
        std::vector<nao::shell::TaskbarMenuItem> items;

        std::string matched_win_id;
        for (const auto& win : window_controller_.windows()) {
            if (win == nullptr) {
                continue;
            }
            if (win->id() == slot.id ||
                contains_case_insensitive(win->id(), slot.id) ||
                contains_case_insensitive(win->title(), slot.label) ||
                contains_case_insensitive(win->title(), slot.id)) {
                matched_win_id = win->id();
                break;
            }
        }

        const auto exec_it = app_exec_enabled_.find(slot.id);
        const bool exec_enabled = (exec_it != app_exec_enabled_.end()) ? exec_it->second : true;

        items.push_back(nao::shell::TaskbarMenuItem{
            "launch",
            "Launch",
            exec_enabled && !slot.exec.empty(),
            false
        });

        if (!matched_win_id.empty()) {
            items.push_back(nao::shell::TaskbarMenuItem{"restore", "Focus / Restore", true, false});
            items.push_back(nao::shell::TaskbarMenuItem{"close_win", "Close Window", true, true});
        }

        items.push_back(nao::shell::TaskbarMenuItem{
            "toggle_exec",
            exec_enabled ? "Disable Execution" : "Enable Execution",
            true,
            false
        });

        auto external_items = external_watcher_.build_menu_for_app(slot.id);
        items.insert(items.end(), external_items.begin(), external_items.end());

        context_menu_.open(
            slot.id,
            std::move(items),
            slot.rect,
            nao::model::Rect{0, 0, screen_w_, screen_h_},
            [this](const std::string& app_id, const std::string& item_id) {
                handle_context_menu_action(app_id, item_id);
            }
        );
        bottom_bar_->set_hovered_slot({});
        needs_redraw_.store(true, std::memory_order_relaxed);
    }

    void AppController::handle_context_menu_action(
        const std::string& app_id,
        const std::string& item_id
    ) {
        if (item_id == "launch") {
            for (const auto& app : apps_) {
                if (app.id == app_id && !app.exec.empty()) {
                    launch_app_command(app.exec);
                    break;
                }
            }
        } else if (item_id == "restore") {
            if (auto* win = window_controller_.find_window(app_id)) {
                if (win->minimized() || !win->visible()) {
                    window_controller_.show_window(app_id);
                } else {
                    window_controller_.focus_window(app_id);
                }
            }
        } else if (item_id == "close_win") {
            window_controller_.close_window(app_id);
        } else if (item_id == "toggle_exec") {
            const auto exec_it = app_exec_enabled_.find(app_id);
            const bool cur_state = (exec_it != app_exec_enabled_.end()) ? exec_it->second : true;
            const bool next_state = !cur_state;
            app_exec_enabled_[app_id] = next_state;
            for (auto& entry : app_entries_) {
                if (entry.id == app_id) {
                    entry.execution = next_state;
                }
            }
        } else if (item_id == "hide_tray") {
            remove_top_bar_tray_item(app_id);
        } else if (item_id == "terminate_app") {
            if (const auto* ext = external_watcher_.find_app(app_id); ext != nullptr && ext->pid > 0) {
                ::kill(static_cast<pid_t>(ext->pid), SIGTERM);
            }
        }
        rebuild_taskbar_layout();
        needs_redraw_.store(true, std::memory_order_relaxed);
    }

    void AppController::handle_slot_click(const nao::model::AppSlot& slot, double px, double py) {
        std::cout << "[click] id=" << slot.id
                << " rect=(" << slot.rect.x << "," << slot.rect.y
                << "," << slot.rect.w << "," << slot.rect.h << ")"
                << " ptr=(" << px << "," << py << ")\n"
                << std::flush;

        if (context_menu_.is_open()) {
            return;
        }
        if (window_controller_.contains_any_open_popup(px, py)) {
            return;
        }
        for (const auto& win : window_controller_.windows()) {
            if (win != nullptr && win->contains(px, py)) {
                return;
            }
        }

        if (slot.id == "settings") {
            if (auto* win = window_controller_.find_window("settings")) {
                const bool next_visible = !win->visible();
                if (next_visible) {
                    window_controller_.show_window("settings");
                    bottom_bar_->set_hovered_slot({});
                } else {
                    window_controller_.hide_window("settings");
                }
                rebuild_taskbar_layout();
                needs_redraw_.store(true, std::memory_order_relaxed);
                std::cout << "[settings] visible=" << next_visible << "\n" << std::flush;
            }
            return;
        }

        const auto action = bottom_bar_->handle_slot_click(layout_.app_slots, px, py);
        if (action.restored_existing) {
            std::cout << "[window] restored existing window id=" << action.restored_window_id
                    << "\n" << std::flush;
            rebuild_taskbar_layout();
            needs_redraw_.store(true, std::memory_order_relaxed);
            return;
        }

        std::string cmd = !action.launch_command.empty() ? action.launch_command : slot.exec;
        std::string label = slot.label;
        for (const auto& app : apps_) {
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
    }

    void AppController::wire_drm_input() {
        drm_input_ = std::make_unique<nao::platform::InputHandler>(screen_w_, screen_h_, "seat0");
        drm_input_->set_app_slots(layout_.app_slots);

        drm_input_->set_on_pointer_event([this](const nao::platform::PointerEvent& ev) {
            pointer_x_ = ev.x;
            pointer_y_ = ev.y;

            if (ev.kind == nao::platform::PointerEvent::Kind::Move) {
                if (context_menu_.handle_pointer_move(ev.x, ev.y)) {
                    bottom_bar_->set_hovered_slot({});
                    needs_redraw_.store(true, std::memory_order_relaxed);
                    return;
                }

                const bool popup_open = window_controller_.has_any_open_popup() || context_menu_.is_open();
                if (window_controller_.handle_pointer_move(ev.x, ev.y)) {
                    bottom_bar_->set_hovered_slot({});
                    needs_redraw_.store(true, std::memory_order_relaxed);
                    return;
                }

                if (!popup_open) {
                    const std::string next_hovered = find_hovered_slot_id(layout_.app_slots, ev.x, ev.y);
                    if (next_hovered != bottom_bar_->hovered_slot()) {
                        bottom_bar_->set_hovered_slot(next_hovered);
                    }
                }
                needs_redraw_.store(true, std::memory_order_relaxed);
            } else if (ev.kind == nao::platform::PointerEvent::Kind::Press &&
                    ev.button == nao::platform::MouseButton::Left) {
                if (context_menu_.is_open()) {
                    const bool inside = context_menu_.handle_pointer_press(ev.x, ev.y);
                    needs_redraw_.store(true, std::memory_order_relaxed);
                    if (inside) {
                        return;
                    }
                }
                const bool popup_before = window_controller_.has_any_open_popup();
                if (window_controller_.handle_pointer_press(ev.x, ev.y)) {
                    needs_redraw_.store(true, std::memory_order_relaxed);
                } else if (popup_before) {
                    needs_redraw_.store(true, std::memory_order_relaxed);
                }
            } else if (ev.kind == nao::platform::PointerEvent::Kind::Press &&
                    ev.button == nao::platform::MouseButton::Right) {
                const std::string hovered_id = find_hovered_slot_id(layout_.app_slots, ev.x, ev.y);
                if (!hovered_id.empty()) {
                    for (const auto& slot : layout_.app_slots) {
                        if (slot.id == hovered_id) {
                            open_taskbar_context_menu(slot);
                            return;
                        }
                    }
                }
                if (context_menu_.is_open()) {
                    context_menu_.close();
                    needs_redraw_.store(true, std::memory_order_relaxed);
                }
            } else if (ev.kind == nao::platform::PointerEvent::Kind::Release &&
                    ev.button == nao::platform::MouseButton::Left) {
                window_controller_.handle_pointer_release();
                needs_redraw_.store(true, std::memory_order_relaxed);
            }
        });

        drm_input_->set_on_slot_click([this](const nao::model::AppSlot& slot) {
            handle_slot_click(slot, drm_input_->pointer().x(), drm_input_->pointer().y());
        });

        drm_input_->set_on_key_event([this](const nao::platform::KeyEvent& ev) {
            const bool pressed = (ev.state == nao::platform::KeyEvent::State::Pressed);
            const bool released = (ev.state == nao::platform::KeyEvent::State::Released);
            if (ev.keycode == KEY_LEFTALT) {
                left_alt_down_ = pressed ? true : (released ? false : left_alt_down_);
            } else if (ev.keycode == KEY_RIGHTALT) {
                right_alt_down_ = pressed ? true : (released ? false : right_alt_down_);
            }

            if (!pressed) {
                return;
            }

            if (auto* win = window_controller_.find_window("settings");
                win != nullptr && win->visible()) {
                if (auto* sw = dynamic_cast<nao::shell::SettingsWindow*>(win)) {
                    bool handled = false;
                    if (ev.keycode == KEY_BACKSPACE) {
                        handled = sw->handle_backspace();
                    } else if (ev.keycode == KEY_DELETE) {
                        handled = sw->handle_delete();
                    } else if (ev.keycode == KEY_LEFT) {
                        handled = sw->handle_move_cursor(-1);
                    } else if (ev.keycode == KEY_RIGHT) {
                        handled = sw->handle_move_cursor(1);
                    } else if (ev.keycode == KEY_ENTER || ev.keycode == KEY_KPENTER) {
                        handled = sw->handle_submit();
                    } else if (ev.codepoint != 0) {
                        handled = sw->handle_char(ev.codepoint);
                    }

                    if (handled) {
                        needs_redraw_.store(true, std::memory_order_relaxed);
                        return;
                    }
                }
            }

            const uint32_t ks = evdev_keycode_to_keysym(ev.keycode);
            if (ks != NoSymbol &&
                nao::shell::handle_shortcut_key(
                    window_controller_,
                    shortcuts_cfg_,
                    ks,
                    left_alt_down_ || right_alt_down_
                )) {
                rebuild_taskbar_layout();
                needs_redraw_.store(true, std::memory_order_relaxed);
                return;
            }

            if (ev.keycode == KEY_ESC) {
                std::cout << "Escape pressed, stopping NaoArch-DE\n" << std::flush;
                flags_.running.store(false, std::memory_order_relaxed);
            }
        });
    }

    void AppController::render_frame() {
        glClearColor(0.06f, 0.08f, 0.11f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        if (background_) {
            background_->draw();
        }
        top_bar_->draw(layout_.top_bar, clock_, bat_);
        bottom_bar_->draw(layout_.bottom_bar, layout_.app_slots);
        window_controller_.draw(screen_w_, screen_h_);
        if (cursor_) {
            const uint32_t resize_edges = window_controller_.hover_resize_edges(pointer_x_, pointer_y_);
            cursor_->set_style(cursor_style_for_resize_edges(resize_edges));
            cursor_->draw(pointer_x_, pointer_y_);
        }
        display_->present_frame();
    }

    int AppController::run() {
        std::cout << "[frame] before draw & present_frame\n" << std::flush;
        render_frame();
        std::cout << "[frame] after present_frame\n" << std::flush;

        using clock_type = std::chrono::steady_clock;
        auto last_status_poll = clock_type::now();

        nao::platform::X11PollerCallbacks x11_callbacks{
            [this](const nao::model::AppSlot& slot) {
                handle_slot_click(slot, pointer_x_, pointer_y_);
            },
            [this](const std::string& cmd) {
                launch_app_command(cmd);
            },
            [this]() {
                std::cout << "Escape pressed, stopping NaoArch-DE\n" << std::flush;
                flags_.running.store(false, std::memory_order_relaxed);
            },
            [this](uint32_t keysym, bool alt_pressed) -> bool {
                const bool handled = nao::shell::handle_shortcut_key(
                    window_controller_,
                    shortcuts_cfg_,
                    keysym,
                    alt_pressed
                );
                if (handled) {
                    rebuild_taskbar_layout();
                }
                return handled;
            },
            [this](const nao::platform::KeyEvent& ev) {
                if (ev.state != nao::platform::KeyEvent::State::Pressed) {
                    return;
                }

                if (auto* win = window_controller_.find_window("settings");
                    win != nullptr && win->visible()) {
                    if (auto* sw = dynamic_cast<nao::shell::SettingsWindow*>(win)) {
                        bool handled = false;
                        if (ev.keycode == KEY_BACKSPACE) {
                            handled = sw->handle_backspace();
                        } else if (ev.keycode == KEY_DELETE) {
                            handled = sw->handle_delete();
                        } else if (ev.keycode == KEY_LEFT) {
                            handled = sw->handle_move_cursor(-1);
                        } else if (ev.keycode == KEY_RIGHT) {
                            handled = sw->handle_move_cursor(1);
                        } else if (ev.keycode == KEY_ENTER || ev.keycode == KEY_KPENTER) {
                            handled = sw->handle_submit();
                        } else if (ev.codepoint != 0) {
                            handled = sw->handle_char(ev.codepoint);
                        }

                        if (handled) {
                            needs_redraw_.store(true, std::memory_order_relaxed);
                        }
                    }
                }
            }
        };

        while (flags_.running.load(std::memory_order_relaxed)) {
            if (x11_poller_ != nullptr) {
                const int prev_w = screen_w_;
                const int prev_h = screen_h_;
                x11_poller_->poll_events(
                    window_controller_,
                    *bottom_bar_,
                    layout_.app_slots,
                    pointer_x_,
                    pointer_y_,
                    needs_redraw_,
                    flags_.running,
                    x11_callbacks
                );
                if (screen_w_ != prev_w || screen_h_ != prev_h) {
                    apply_screen_metrics(true);
                }
            } else if (drm_input_ != nullptr) {
                drm_input_->poll_and_dispatch(16);
            }

            if (needs_redraw_.exchange(false, std::memory_order_relaxed)) {
                render_frame();
            }

            const auto now = clock_type::now();
            if (now - last_status_poll >= std::chrono::seconds(1)) {
                last_status_poll = now;
                external_watcher_.poll();
                const auto next_clock = power_.format_clock("%H:%M");
                const auto next_bat = power_.read_battery();
                if (next_clock != clock_ ||
                    next_bat.capacity != bat_.capacity ||
                    next_bat.status != bat_.status ||
                    needs_redraw_.exchange(false, std::memory_order_relaxed)) {
                    clock_ = next_clock;
                    bat_ = next_bat;
                    render_frame();
                }
            }
        }

        terminate_spawned_children();
        if (use_x11_) {
            nao::platform::cleanup_x11_session();
        }

        const int sig = flags_.signal_num.load(std::memory_order_relaxed);
        if (sig != 0) {
            std::cout << "Exiting on signal " << sig << "\n" << std::flush;
        } else {
            std::cout << "Exiting loop cleanly\n" << std::flush;
        }

        return 0;
    }
} // namespace nao::app