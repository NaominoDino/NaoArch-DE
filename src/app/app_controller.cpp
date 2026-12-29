// src/app/app_controller.cpp
#include "app/app_controller.hpp"
#include "app/shell_config.hpp"
#include "platform/x11_session.hpp"

#include <GLES2/gl2.h>
#include <chrono>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <utility>

#ifndef NAO_DEFAULT_FONT_PATH
#define NAO_DEFAULT_FONT_PATH "/usr/share/fonts/TTF/DejaVuSans.ttf"
#endif

namespace nao::app {
    namespace {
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

    void AppController::bind_module_contexts() {
        brightness_ctx_ = BrightnessOverlayContext{
            screen_w_,
            screen_h_,
            top_bar_.get(),
            &brightness_controller_,
            &brightness_popup_shader_,
            &brightness_popup_layout_,
            font_atlas_.get(),
            &needs_redraw_
        };

        sound_ctx_ = SoundOverlayContext{
            screen_w_,
            screen_h_,
            top_bar_.get(),
            &sound_controller_,
            &sound_popup_shader_,
            &sound_popup_layout_,
            font_atlas_.get(),
            &needs_redraw_
        };

        settings_ctx_ = SettingsModuleContext{
            &flags_,
            use_x11_,
            active_target_,
            display_.get(),
            &screen_w_,
            &screen_h_,
            &metrics_,
            &top_bar_cfg_,
            &bar_cfg_,
            &app_entries_,
            top_bar_.get(),
            bottom_bar_.get(),
            &window_controller_,
            font_atlas_,
            &needs_redraw_,
            [this]() { rebuild_taskbar_layout(); },
            [this](bool rebuild_settings) { apply_screen_metrics(rebuild_settings); },
            [this](const std::vector<nao::shell::AppEntryConfig>& updated) {
                sync_apps_from_entries(updated);
            }
        };

        apps_ctx_ = AppsModuleContext{
            screen_w_,
            screen_h_,
            &metrics_,
            &layout_engine_,
            &layout_,
            &apps_,
            &app_exec_enabled_,
            &app_entries_,
            bottom_bar_.get(),
            &window_controller_,
            &context_menu_,
            &external_watcher_,
            &drm_input_,
            &needs_redraw_,
            [this](const std::string& cmd) { launch_app_command(cmd); },
            [this](const std::string& id) { remove_top_bar_tray_item(id); }
        };

        drm_input_ctx_ = DrmInputContext{
            screen_w_,
            screen_h_,
            &drm_input_,
            &layout_.app_slots,
            bottom_bar_.get(),
            &window_controller_,
            &context_menu_,
            &shortcuts_cfg_,
            &pointer_x_,
            &pointer_y_,
            &left_alt_down_,
            &right_alt_down_,
            &flags_.running,
            &needs_redraw_,
            [this](double px, double py) { return handle_brightness_pointer_move(px, py); },
            [this](double px, double py) { return handle_brightness_pointer_press(px, py); },
            [this]() { return handle_brightness_pointer_release(); },
            [this](double delta_y, double px, double py) {
                return handle_brightness_pointer_wheel(delta_y, px, py);
            },
            [this](double px, double py) { return handle_sound_pointer_move(px, py); },
            [this](double px, double py) { return handle_sound_pointer_press(px, py); },
            [this]() { return handle_sound_pointer_release(); },
            [this](double delta_y, double px, double py) {
                return handle_sound_pointer_wheel(delta_y, px, py);
            },
            [this](const nao::model::AppSlot& slot, double px, double py) {
                handle_slot_click(slot, px, py);
            },
            [this](const nao::model::AppSlot& slot) { open_taskbar_context_menu(slot); },
            [this]() { rebuild_taskbar_layout(); }
        };

        x11_input_ctx_ = X11InputContext{
            use_x11_,
            display_.get(),
            &x11_poller_,
            &screen_w_,
            &screen_h_,
            font_atlas_,
            &window_controller_,
            bottom_bar_.get(),
            &layout_.app_slots,
            &shortcuts_cfg_,
            &pointer_x_,
            &pointer_y_,
            &flags_,
            &needs_redraw_,
            [this](const nao::model::AppSlot& slot, double px, double py) {
                handle_slot_click(slot, px, py);
            },
            [this](const std::string& cmd) { launch_app_command(cmd); },
            [this]() { rebuild_taskbar_layout(); },
            [this](bool rebuild_settings) { apply_screen_metrics(rebuild_settings); },
            [this](double px, double py) { return handle_brightness_pointer_move(px, py); },
            [this](double px, double py) { return handle_brightness_pointer_press(px, py); },
            [this]() { return handle_brightness_pointer_release(); },
            [this](double delta_y, double px, double py) {
                return handle_brightness_pointer_wheel(delta_y, px, py);
            },
            [this](double px, double py) { return handle_sound_pointer_move(px, py); },
            [this](double px, double py) { return handle_sound_pointer_press(px, py); },
            [this]() { return handle_sound_pointer_release(); },
            [this](double delta_y, double px, double py) {
                return handle_sound_pointer_wheel(delta_y, px, py);
            }
        };

        tray_ctx_ = TrayModuleContext{
            top_bar_.get(),
            &external_watcher_,
            &needs_redraw_
        };

        display_ctx_ = DisplayModuleContext{
            &flags_,
            use_x11_,
            active_target_,
            &display_,
            &power_,
            &top_bar_cfg_,
            &bar_cfg_,
            &metrics_,
            &screen_w_,
            &screen_h_,
            &clock_,
            &bat_,
            top_bar_.get(),
            bottom_bar_.get(),
            cursor_.get(),
            &drm_input_,
            &window_controller_,
            &brightness_controller_,
            &settings_bounds_,
            &needs_redraw_,
            [this]() { rebuild_taskbar_layout(); },
            [this]() { sync_brightness_popup_layout(); },
            [this]() { poll_external_app_watcher(tray_ctx_); },
            [this]() { render_frame(); }
        };
    }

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

        display_ = create_display_backend(use_x11_, init_w, init_h, init_hz, env_display);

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
        brightness_popup_shader_ = std::make_unique<nao::shell::SettingsWindowShader>();
        sound_popup_shader_ = std::make_unique<nao::shell::SettingsWindowShader>();

        pointer_x_ = static_cast<double>(screen_w_) / 2.0;
        pointer_y_ = static_cast<double>(screen_h_) / 2.0;

        settings_bounds_ = compute_settings_bounds(screen_w_, screen_h_, metrics_);
        std::cout << "[settings] bounds=(" << settings_bounds_.x << "," << settings_bounds_.y
                  << "," << settings_bounds_.w << "," << settings_bounds_.h << ")\n" << std::flush;

        const auto display_state = seed_display_flags_and_state(*display_, flags_, active_target_);
        window_controller_ = nao::shell::WindowController(nao::model::Rect{0, 0, screen_w_, screen_h_});

        bind_module_contexts();

        brightness_controller_.set_on_state_changed([this](const nao::model::BrightnessState&) {
            sync_brightness_popup_layout();
            needs_redraw_.store(true, std::memory_order_relaxed);
        });

        sound_controller_.set_on_state_changed([this](const nao::model::SoundState&) {
            sync_sound_popup_layout();
            needs_redraw_.store(true, std::memory_order_relaxed);
        });

        sync_brightness_popup_layout();
        sync_sound_popup_layout();

        wire_external_app_watcher(tray_ctx_, use_x11_, env_display);

        window_controller_.add_window(create_settings_window(settings_bounds_, display_state, settings_ctx_));
        rebuild_taskbar_layout();

        wire_x11_focus_callback(x11_input_ctx_);
        wire_bottom_bar_callbacks(apps_ctx_);

        if (use_x11_) {
            init_x11_poller(x11_input_ctx_);
        } else {
            wire_drm_input();
        }
    }

    void AppController::request_backend_switch(
        nao::shell::RenderTargetBackend target,
        uint32_t width,
        uint32_t height,
        uint32_t refresh_hz
    ) noexcept {
        if (target == active_target_) {
            return;
        }

        const uint32_t w = width > 0 ? width : (display_ ? display_->width() : 1280);
        const uint32_t h = height > 0 ? height : (display_ ? display_->height() : 720);
        const uint32_t hz = refresh_hz > 0 ? refresh_hz : (display_ ? display_->refresh_hz() : 60);

        sound_controller_.set_popup_open(false);
        brightness_controller_.set_popup_open(false);
        context_menu_.close();
        if (auto* win = window_controller_.find_window("settings")) {
            window_controller_.hide_window("settings");
        }

        flags_.reexec_width.store(w, std::memory_order_relaxed);
        flags_.reexec_height.store(h, std::memory_order_relaxed);
        flags_.reexec_hz.store(hz, std::memory_order_relaxed);
        flags_.pending_render_target.store(target, std::memory_order_relaxed);
        flags_.reexec_requested.store(true, std::memory_order_relaxed);
        flags_.running.store(false, std::memory_order_relaxed);
        needs_redraw_.store(false, std::memory_order_relaxed);
    }

    void AppController::release_graphics_for_reexec() noexcept {
        sound_controller_.set_popup_open(false);
        brightness_controller_.set_popup_open(false);
        context_menu_.close();

        x11_poller_.reset();
        drm_input_.reset();
        sound_popup_shader_.reset();
        brightness_popup_shader_.reset();
        cursor_.reset();
        bottom_bar_.reset();
        top_bar_.reset();
        background_.reset();
        font_atlas_.reset();
        display_.reset();
    }

    void AppController::upsert_top_bar_tray_item(const nao::shell::TopBarTrayItem& item) {
        nao::app::upsert_top_bar_tray_item(tray_ctx_, item);
    }

    void AppController::remove_top_bar_tray_item(const std::string& id) {
        nao::app::remove_top_bar_tray_item(tray_ctx_, id);
    }

    void AppController::sync_brightness_popup_layout() {
        brightness_ctx_.screen_w = screen_w_;
        brightness_ctx_.screen_h = screen_h_;
        nao::app::sync_brightness_popup_layout(brightness_ctx_);
    }

    bool AppController::handle_brightness_pointer_move(double px, double py) {
        brightness_ctx_.screen_w = screen_w_;
        brightness_ctx_.screen_h = screen_h_;
        return nao::app::handle_brightness_pointer_move(brightness_ctx_, px, py);
    }

    bool AppController::handle_brightness_pointer_press(double px, double py) {
        brightness_ctx_.screen_w = screen_w_;
        brightness_ctx_.screen_h = screen_h_;
        const bool handled = nao::app::handle_brightness_pointer_press(brightness_ctx_, px, py);
        if (handled && brightness_controller_.state().popup_open) {
            sound_controller_.set_popup_open(false);
        }
        return handled;
    }

    bool AppController::handle_brightness_pointer_release() {
        return nao::app::handle_brightness_pointer_release(brightness_ctx_);
    }

    bool AppController::handle_brightness_pointer_wheel(double delta_y, double px, double py) {
        brightness_ctx_.screen_w = screen_w_;
        brightness_ctx_.screen_h = screen_h_;
        return nao::app::handle_brightness_pointer_wheel(brightness_ctx_, delta_y, px, py);
    }

    void AppController::sync_sound_popup_layout() {
        sound_ctx_.screen_w = screen_w_;
        sound_ctx_.screen_h = screen_h_;
        nao::app::sync_sound_popup_layout(sound_ctx_);
    }

    bool AppController::handle_sound_pointer_move(double px, double py) {
        sound_ctx_.screen_w = screen_w_;
        sound_ctx_.screen_h = screen_h_;
        return nao::app::handle_sound_pointer_move(sound_ctx_, px, py);
    }

    bool AppController::handle_sound_pointer_press(double px, double py) {
        sound_ctx_.screen_w = screen_w_;
        sound_ctx_.screen_h = screen_h_;
        const bool handled = nao::app::handle_sound_pointer_press(sound_ctx_, px, py);
        if (handled && sound_controller_.state().popup_open) {
            brightness_controller_.set_popup_open(false);
        }
        return handled;
    }

    bool AppController::handle_sound_pointer_release() {
        return nao::app::handle_sound_pointer_release(sound_ctx_);
    }

    bool AppController::handle_sound_pointer_wheel(double delta_y, double px, double py) {
        sound_ctx_.screen_w = screen_w_;
        sound_ctx_.screen_h = screen_h_;
        return nao::app::handle_sound_pointer_wheel(sound_ctx_, delta_y, px, py);
    }

    void AppController::sync_apps_from_entries(const std::vector<nao::shell::AppEntryConfig>& updated) {
        apps_ctx_.screen_w = screen_w_;
        apps_ctx_.screen_h = screen_h_;
        nao::app::sync_apps_from_entries(apps_ctx_, updated);
    }

    void AppController::rebuild_taskbar_layout() {
        apps_ctx_.screen_w = screen_w_;
        apps_ctx_.screen_h = screen_h_;
        nao::app::rebuild_taskbar_layout(apps_ctx_);
    }

    void AppController::apply_screen_metrics(bool rebuild_settings) {
        nao::app::apply_screen_metrics(display_ctx_, rebuild_settings);
        sync_brightness_popup_layout();
        sync_sound_popup_layout();
    }

    void AppController::open_taskbar_context_menu(const nao::model::AppSlot& slot) {
        apps_ctx_.screen_w = screen_w_;
        apps_ctx_.screen_h = screen_h_;
        nao::app::open_taskbar_context_menu(apps_ctx_, slot);
    }

    void AppController::handle_context_menu_action(
        const std::string& app_id,
        const std::string& item_id
    ) {
        apps_ctx_.screen_w = screen_w_;
        apps_ctx_.screen_h = screen_h_;
        nao::app::handle_context_menu_action(apps_ctx_, app_id, item_id);
    }

    void AppController::handle_slot_click(const nao::model::AppSlot& slot, double px, double py) {
        apps_ctx_.screen_w = screen_w_;
        apps_ctx_.screen_h = screen_h_;
        nao::app::handle_slot_click(apps_ctx_, slot, px, py);
    }

    void AppController::wire_drm_input() {
        drm_input_ctx_.screen_w = screen_w_;
        drm_input_ctx_.screen_h = screen_h_;
        nao::app::wire_drm_input(drm_input_ctx_);
    }

    void AppController::render_frame() {
        if (!display_) {
            return;
        }
        glViewport(0, 0, screen_w_, screen_h_);
        glClearColor(0.06f, 0.08f, 0.11f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        if (background_) {
            background_->draw();
        }

        nao::shell::TopBarBrightnessView bri_view{};
        bri_view.enabled = true;
        bri_view.state = brightness_controller_.state();

        nao::shell::TopBarSoundView snd_view{};
        snd_view.enabled = true;
        snd_view.state = sound_controller_.state();

        top_bar_->draw(layout_.top_bar, clock_, bat_, bri_view, snd_view);
        bottom_bar_->draw(layout_.bottom_bar, layout_.app_slots);
        window_controller_.draw(screen_w_, screen_h_);

        brightness_ctx_.screen_w = screen_w_;
        brightness_ctx_.screen_h = screen_h_;
        nao::app::render_brightness_popup(brightness_ctx_);

        sound_ctx_.screen_w = screen_w_;
        sound_ctx_.screen_h = screen_h_;
        nao::app::render_sound_popup(sound_ctx_);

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

        auto last_status_poll = std::chrono::steady_clock::now();

        while (flags_.running.load(std::memory_order_relaxed)) {
            if (x11_poller_ != nullptr) {
                poll_x11_events_once(x11_input_ctx_);
            } else if (drm_input_ != nullptr) {
                drm_input_->poll_and_dispatch(16);
            }

            if (needs_redraw_.exchange(false, std::memory_order_relaxed)) {
                render_frame();
            }

            poll_status_tick(display_ctx_, last_status_poll);
        }

        terminate_spawned_children();
        const bool reexec_requested = flags_.reexec_requested.load(std::memory_order_relaxed);
        const auto pending_target = flags_.pending_render_target.load(std::memory_order_relaxed);
        if (use_x11_ && (!reexec_requested || pending_target == nao::shell::RenderTargetBackend::DrmKms)) {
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