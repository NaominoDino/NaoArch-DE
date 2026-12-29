#pragma once

#include "app/app_controller_apps.hpp"
#include "app/app_controller_brightness.hpp"
#include "app/app_controller_display.hpp"
#include "app/app_controller_input_drm.hpp"
#include "app/app_controller_input_x11.hpp"
#include "app/app_controller_settings.hpp"
#include "app/app_controller_sound.hpp"
#include "app/app_controller_tray.hpp"
#include "app/process_lifecycle.hpp"
#include "compositor/views/settings_window_shader.hpp"
#include "compositor/widgets/taskbar_context_menu.hpp"
#include "compositor/window_controller.hpp"
#include "interface/i_display.hpp"
#include "model/brightness/brightness_popup_layout.hpp"
#include "model/shell_layout.hpp"
#include "model/sound/sound_popup_layout.hpp"
#include "platform/battery_info.hpp"
#include "platform/input_handler.hpp"
#include "platform/power.hpp"
#include "platform/x11_event_poller.hpp"
#include "render/background_renderer.hpp"
#include "render/cursor_renderer.hpp"
#include "render/font_atlas.hpp"
#include "shell/bottom_bar/bottom_bar.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"
#include "shell/external_app_watcher.hpp"
#include "shell/layout.hpp"
#include "shell/shortcuts_config.hpp"
#include "shell/top_bar.hpp"
#include "shell/top_bar/brightness_controller.hpp"
#include "shell/top_bar/sound_controller.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace nao::app {
    class AppController final {
    public:
        explicit AppController(RuntimeFlags& flags);
        int run();

        void request_backend_switch(
            nao::shell::RenderTargetBackend target,
            uint32_t width,
            uint32_t height,
            uint32_t refresh_hz
        ) noexcept;
        void release_graphics_for_reexec() noexcept;

        void upsert_top_bar_tray_item(const nao::shell::TopBarTrayItem& item);
        void remove_top_bar_tray_item(const std::string& id);

    private:
        void bind_module_contexts();
        void sync_apps_from_entries(const std::vector<nao::shell::AppEntryConfig>& updated);
        void rebuild_taskbar_layout();
        void apply_screen_metrics(bool rebuild_settings);
        void handle_slot_click(const nao::model::AppSlot& slot, double px, double py);
        void open_taskbar_context_menu(const nao::model::AppSlot& slot);
        void handle_context_menu_action(const std::string& app_id, const std::string& item_id);
        void wire_drm_input();
        void render_frame();

        void sync_brightness_popup_layout();
        bool handle_brightness_pointer_move(double px, double py);
        bool handle_brightness_pointer_press(double px, double py);
        bool handle_brightness_pointer_release();
        bool handle_brightness_pointer_wheel(double delta_y, double px, double py);

        void sync_sound_popup_layout();
        bool handle_sound_pointer_move(double px, double py);
        bool handle_sound_pointer_press(double px, double py);
        bool handle_sound_pointer_release();
        bool handle_sound_pointer_wheel(double delta_y, double px, double py);

        RuntimeFlags& flags_;
        bool use_x11_ = false;
        nao::shell::RenderTargetBackend active_target_ = nao::shell::RenderTargetBackend::X11;

        std::unique_ptr<nao::interface::IDisplay> display_;
        nao::platform::SysfsPowerProvider power_{"BAT0"};
        nao::shell::StandardBarLayoutEngine layout_engine_;

        nao::shell::TopBarConfig top_bar_cfg_{};
        nao::shell::BottomBarConfig bar_cfg_{};
        nao::shell::ShortcutsConfig shortcuts_cfg_{};

        int screen_w_ = 0;
        int screen_h_ = 0;
        nao::model::BarMetricsConfig metrics_{};

        std::vector<nao::model::AppConfigItem> apps_;
        std::unordered_map<std::string, bool> app_exec_enabled_;
        std::vector<nao::shell::AppEntryConfig> app_entries_;

        nao::model::ShellLayout layout_{};
        std::string clock_;
        nao::platform::BatteryInfo bat_{};

        std::unique_ptr<nao::render::BackgroundRenderer> background_;
        std::shared_ptr<nao::render::FontAtlas> font_atlas_;

        std::unique_ptr<nao::shell::TopBar> top_bar_;
        std::unique_ptr<nao::shell::BottomBar> bottom_bar_;
        std::unique_ptr<nao::render::CursorRenderer> cursor_;
        nao::shell::TaskbarContextMenu context_menu_;
        nao::shell::ExternalAppWatcher external_watcher_;
        nao::shell::WindowController window_controller_{{0, 0, 1, 1}};
        nao::model::Rect settings_bounds_{};

        nao::shell::BrightnessController brightness_controller_{};
        std::unique_ptr<nao::shell::SettingsWindowShader> brightness_popup_shader_;
        nao::model::BrightnessPopupLayout brightness_popup_layout_{};

        nao::shell::SoundController sound_controller_{};
        std::unique_ptr<nao::shell::SettingsWindowShader> sound_popup_shader_;
        nao::model::SoundPopupLayout sound_popup_layout_{};

        std::unique_ptr<nao::platform::InputHandler> drm_input_;
        std::unique_ptr<nao::platform::X11EventPoller> x11_poller_;

        double pointer_x_ = 0.0;
        double pointer_y_ = 0.0;
        bool left_alt_down_ = false;
        bool right_alt_down_ = false;
        std::atomic<bool> needs_redraw_{true};

        BrightnessOverlayContext brightness_ctx_{};
        SoundOverlayContext sound_ctx_{};
        SettingsModuleContext settings_ctx_{};
        AppsModuleContext apps_ctx_{};
        DrmInputContext drm_input_ctx_{};
        X11InputContext x11_input_ctx_{};
        TrayModuleContext tray_ctx_{};
        DisplayModuleContext display_ctx_{};
    };
} // namespace nao::app