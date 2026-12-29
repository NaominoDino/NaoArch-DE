#pragma once

#include "compositor/views/settings_window_shader.hpp"
#include "compositor/widgets/sound_widget.hpp"
#include "model/shell_layout.hpp"
#include "model/sound/sound_popup_layout.hpp"
#include "render/font_atlas.hpp"
#include "shell/top_bar.hpp"
#include "shell/top_bar/sound_controller.hpp"

#include <atomic>
#include <memory>

namespace nao::app {
    struct SoundOverlayContext {
        int screen_w = 0;
        int screen_h = 0;
        nao::shell::TopBar* top_bar = nullptr;
        nao::shell::SoundController* controller = nullptr;
        std::unique_ptr<nao::shell::SettingsWindowShader>* shader = nullptr;
        nao::model::SoundPopupLayout* popup_layout = nullptr;
        const nao::render::FontAtlas* font_atlas = nullptr;
        std::atomic<bool>* needs_redraw = nullptr;
    };

    void sync_sound_popup_layout(SoundOverlayContext& ctx);
    bool handle_sound_pointer_move(SoundOverlayContext& ctx, double px, double py);
    bool handle_sound_pointer_press(SoundOverlayContext& ctx, double px, double py);
    bool handle_sound_pointer_release(SoundOverlayContext& ctx);
    bool handle_sound_pointer_wheel(SoundOverlayContext& ctx, double delta_y, double px, double py);
    void render_sound_popup(SoundOverlayContext& ctx);
} // namespace nao::app