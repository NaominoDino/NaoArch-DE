#pragma once

#include "compositor/views/settings_window_shader.hpp"
#include "compositor/widgets/brightness_widget.hpp"
#include "model/brightness/brightness_popup_layout.hpp"
#include "model/shell_layout.hpp"
#include "render/font_atlas.hpp"
#include "shell/top_bar.hpp"
#include "shell/top_bar/brightness_controller.hpp"

#include <atomic>
#include <memory>

namespace nao::app {
    struct BrightnessOverlayContext {
        int screen_w = 0;
        int screen_h = 0;
        nao::shell::TopBar* top_bar = nullptr;
        nao::shell::BrightnessController* controller = nullptr;
        std::unique_ptr<nao::shell::SettingsWindowShader>* shader = nullptr;
        nao::model::BrightnessPopupLayout* popup_layout = nullptr;
        const nao::render::FontAtlas* font_atlas = nullptr;
        std::atomic<bool>* needs_redraw = nullptr;
    };

    void sync_brightness_popup_layout(BrightnessOverlayContext& ctx);
    bool handle_brightness_pointer_move(BrightnessOverlayContext& ctx, double px, double py);
    bool handle_brightness_pointer_press(BrightnessOverlayContext& ctx, double px, double py);
    bool handle_brightness_pointer_release(BrightnessOverlayContext& ctx);
    bool handle_brightness_pointer_wheel(BrightnessOverlayContext& ctx, double delta_y, double px, double py);
    void render_brightness_popup(BrightnessOverlayContext& ctx);
} // namespace nao::app