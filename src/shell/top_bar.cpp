#include "shell/top_bar.hpp"
#include "render/gl_program.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"
#include "shell/top_bar_shaders.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

#ifndef NAO_DEFAULT_FONT_PATH
#define NAO_DEFAULT_FONT_PATH "/usr/share/fonts/TTF/DejaVuSans.ttf"
#endif

namespace nao::shell {
    namespace {

    constexpr int kBatteryWidgetWidth = 136;
    constexpr int kBrightnessPillWidth = 88;
    constexpr int kSoundPillWidth = 92;
    constexpr int kTopBarFontPx = 14;
    constexpr int kTrayGap = 8;

    } // namespace

    TopBar::TopBar(int screen_w, int screen_h)
        : TopBar(screen_w, screen_h, TopBarConfig{}) {}

    TopBar::TopBar(int screen_w, int screen_h, const TopBarConfig& config)
        : screen_w_(screen_w), screen_h_(screen_h), config_(config) {
        set_transparency(config_.transparency);
        try {
            init_shaders();
            init_quad();
            font_atlas_ = std::make_unique<nao::render::FontAtlas>(
                NAO_DEFAULT_FONT_PATH,
                kTopBarFontPx
            );
        } catch (...) {
            cleanup();
            throw;
        }
    }

    TopBar::~TopBar() {
        cleanup();
    }

    void TopBar::set_screen_size(int screen_w, int screen_h) noexcept {
        screen_w_ = screen_w;
        screen_h_ = screen_h;
    }

    void TopBar::set_config(const TopBarConfig& config) noexcept {
        config_ = config;
        set_transparency(config_.transparency);
    }

    void TopBar::set_tray_items(std::vector<TopBarTrayItem> items) {
        tray_items_ = std::move(items);
    }

    void TopBar::upsert_tray_item(const TopBarTrayItem& item) {
        for (auto& existing : tray_items_) {
            if (existing.id == item.id) {
                existing = item;
                return;
            }
        }
        tray_items_.push_back(item);
    }

    void TopBar::remove_tray_item(const std::string& id) {
        tray_items_.erase(
            std::remove_if(
                tray_items_.begin(),
                tray_items_.end(),
                [&](const TopBarTrayItem& it) { return it.id == id; }
            ),
            tray_items_.end()
        );
    }

    void TopBar::set_transparency(int transparency_percent) noexcept {
        config_.transparency = std::clamp(transparency_percent, 0, 100);
    }

    void TopBar::init_shaders() {
        rect_program_ = nao::render::gl::try_link_program(
            shaders::kTopBarRectVertexShader,
            shaders::kTopBarRectFragmentShader,
            {},
            "TopBarRect"
        );
        if (rect_program_ == 0) {
            throw std::runtime_error("TopBar: failed to link rect shader program");
        }
        rect_pos_loc_ = glGetAttribLocation(rect_program_, "a_pos");
        rect_color_loc_ = glGetUniformLocation(rect_program_, "u_color");
    }

    void TopBar::init_quad() {
        const float empty[24]{};
        glGenBuffers(1, &vbo_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferData(GL_ARRAY_BUFFER, sizeof(empty), empty, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    void TopBar::draw_rect(int x, int y, int w, int h, float r, float g, float b, float a) const {
        if (rect_program_ == 0 || vbo_ == 0 || screen_w_ <= 0 || screen_h_ <= 0 || w <= 0 || h <= 0) {
            return;
        }

        const auto quad = nao::render::gl::build_screen_quad(
            screen_w_,
            screen_h_,
            static_cast<float>(x),
            static_cast<float>(y),
            static_cast<float>(w),
            static_cast<float>(h)
        );

        glUseProgram(rect_program_);
        if (rect_color_loc_ >= 0) {
            glUniform4f(rect_color_loc_, r, g, b, a);
        }

        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(quad), quad.data());

        if (rect_pos_loc_ >= 0) {
            glEnableVertexAttribArray(static_cast<GLuint>(rect_pos_loc_));
            glVertexAttribPointer(
                static_cast<GLuint>(rect_pos_loc_),
                2,
                GL_FLOAT,
                GL_FALSE,
                static_cast<GLsizei>(2 * sizeof(float)),
                reinterpret_cast<const void*>(0)
            );
        }

        glDrawArrays(GL_TRIANGLES, 0, 6);

        if (rect_pos_loc_ >= 0) {
            glDisableVertexAttribArray(static_cast<GLuint>(rect_pos_loc_));
        }
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    void TopBar::draw_text(
        int x,
        int y,
        const std::string& text,
        const RgbaColor& color
    ) const {
        if (!font_atlas_ || !font_atlas_->valid() || text.empty() || screen_w_ <= 0 || screen_h_ <= 0) {
            return;
        }

        font_atlas_->draw_text(
            screen_w_,
            screen_h_,
            text,
            static_cast<float>(x),
            static_cast<float>(y),
            color
        );
    }

    void TopBar::draw_battery_widget(
        int x,
        int pill_y,
        int pill_h,
        int font_y,
        float alpha_scale,
        const nao::platform::BatteryInfo& battery
    ) const {
        draw_rect(x, pill_y, kBatteryWidgetWidth, pill_h, 0.15f, 0.18f, 0.24f, 0.92f * alpha_scale);

        if (!battery.available) {
            draw_text(x + 8, font_y, "NO BAT", RgbaColor{0.75f, 0.78f, 0.82f, 1.0f});
            return;
        }

        const int clamped = std::clamp(battery.capacity, 0, 100);
        const int fill_w = (kBatteryWidgetWidth * clamped) / 100;
        float r = 0.20f, g = 0.72f, b = 0.38f;
        if (battery.is_charging()) {
            r = 0.22f; g = 0.62f; b = 0.92f;
        } else if (clamped <= 20) {
            r = 0.85f; g = 0.24f; b = 0.24f;
        } else if (clamped <= 45) {
            r = 0.88f; g = 0.65f; b = 0.18f;
        }

        if (fill_w > 0) {
            draw_rect(x, pill_y, fill_w, pill_h, r, g, b, 0.95f * alpha_scale);
        }

        const std::string bat_label = std::to_string(clamped) + "%";
        draw_text(x + 8, font_y, bat_label, RgbaColor{1.0f, 1.0f, 1.0f, 1.0f});
    }

    void TopBar::draw_brightness_pill(
        int x,
        int w,
        int pill_y,
        int pill_h,
        int font_y,
        float alpha_scale,
        const nao::model::BrightnessState& state
    ) const {
        const float bg_r = state.popup_open ? 0.28f : (state.hovered ? 0.24f : 0.16f);
        const float bg_g = state.popup_open ? 0.36f : (state.hovered ? 0.30f : 0.21f);
        const float bg_b = state.popup_open ? 0.50f : (state.hovered ? 0.42f : 0.30f);

        draw_rect(x, pill_y, w, pill_h, bg_r, bg_g, bg_b, 0.92f * alpha_scale);

        const std::string label = state.available
            ? ("BRI " + std::to_string(std::clamp(state.percent, 0, 100)) + "%")
            : "BRI N/A";
        if (w >= 16) {
            draw_text(x + 8, font_y, label, RgbaColor{0.96f, 0.97f, 0.99f, 1.0f});
        }
    }

    void TopBar::draw_sound_pill(
        int x,
        int w,
        int pill_y,
        int pill_h,
        int font_y,
        float alpha_scale,
        const nao::model::SoundState& state
    ) const {
        float bg_r = state.popup_open ? 0.28f : (state.hovered ? 0.24f : 0.16f);
        float bg_g = state.popup_open ? 0.36f : (state.hovered ? 0.30f : 0.21f);
        float bg_b = state.popup_open ? 0.50f : (state.hovered ? 0.42f : 0.30f);
        if (state.muted) {
            bg_r = state.popup_open ? 0.58f : (state.hovered ? 0.50f : 0.40f);
            bg_g = 0.20f;
            bg_b = 0.24f;
        }

        draw_rect(x, pill_y, w, pill_h, bg_r, bg_g, bg_b, 0.92f * alpha_scale);

        const std::string label = state.muted
            ? "SND MUTE"
            : ("SND " + std::to_string(std::clamp(state.volume_percent, 0, 100)) + "%");
        if (w >= 16) {
            draw_text(x + 8, font_y, label, RgbaColor{0.96f, 0.97f, 0.99f, 1.0f});
        }
    }

    void TopBar::draw(
        const nao::model::Rect& top_bar,
        const std::string& clock_text,
        const nao::platform::BatteryInfo& battery
    ) const {
        TopBarBrightnessView disabled_bri{};
        disabled_bri.enabled = false;
        TopBarSoundView disabled_snd{};
        disabled_snd.enabled = false;
        draw(top_bar, clock_text, battery, disabled_bri, disabled_snd);
    }

    void TopBar::draw(
        const nao::model::Rect& top_bar,
        const std::string& clock_text,
        const nao::platform::BatteryInfo& battery,
        const TopBarBrightnessView& brightness
    ) const {
        TopBarSoundView disabled_snd{};
        disabled_snd.enabled = false;
        draw(top_bar, clock_text, battery, brightness, disabled_snd);
    }

    void TopBar::draw(
        const nao::model::Rect& top_bar,
        const std::string& clock_text,
        const nao::platform::BatteryInfo& battery,
        const TopBarBrightnessView& brightness,
        const TopBarSoundView& sound
    ) const {
        if (rect_program_ == 0 || vbo_ == 0 || top_bar.empty()) {
            brightness_rect_ = {};
            sound_rect_ = {};
            return;
        }

        const float alpha_scale = transparency_to_alpha_scale(config_.transparency);

        nao::render::gl::set_2d_overlay_state(true);

        draw_rect(top_bar.x, top_bar.y, top_bar.w, top_bar.h, 0.07f, 0.09f, 0.13f, 0.88f * alpha_scale);

        const int pad_y = top_bar.h > 10 ? 5 : 1;
        const int pill_h = std::max(4, top_bar.h - pad_y * 2);
        const int pill_y = top_bar.y + pad_y;
        const float fh = (font_atlas_ && font_atlas_->valid())
            ? static_cast<float>(font_atlas_->pixel_height())
            : static_cast<float>(std::max(7, std::min(14, pill_h - 6)));
        const int font_h = static_cast<int>(fh);
        const int font_y = pill_y + static_cast<int>((static_cast<float>(pill_h) - fh) * 0.5f);

        int clock_right_edge = top_bar.x + 12;
        if (!clock_text.empty()) {
            const float measured_w = (font_atlas_ && font_atlas_->valid())
                ? font_atlas_->measure_text_width(clock_text)
                : static_cast<float>(static_cast<int>(clock_text.size()) * (font_h + 2));
            const int clock_w = static_cast<int>(measured_w) + 16;
            draw_rect(top_bar.x + 12, pill_y, clock_w, pill_h, 0.18f, 0.24f, 0.34f, 0.92f * alpha_scale);
            draw_text(top_bar.x + 20, font_y, clock_text, RgbaColor{0.96f, 0.97f, 0.99f, 1.0f});
            clock_right_edge = top_bar.x + 12 + clock_w;
        }

        const int bat_x = top_bar.x + top_bar.w - kBatteryWidgetWidth - 12;
        draw_battery_widget(bat_x, pill_y, pill_h, font_y, alpha_scale, battery);

        int right_limit_x = bat_x;
        if (brightness.enabled) {
            const int avail_w = right_limit_x - kTrayGap - (clock_right_edge + kTrayGap);
            const int bri_w = std::min(kBrightnessPillWidth, avail_w);
            if (bri_w >= 24) {
                const int bri_x = right_limit_x - kTrayGap - bri_w;
                brightness_rect_ = nao::model::Rect{bri_x, pill_y, bri_w, pill_h};
                draw_brightness_pill(bri_x, bri_w, pill_y, pill_h, font_y, alpha_scale, brightness.state);
                right_limit_x = bri_x;
            } else {
                brightness_rect_ = {};
            }
        } else {
            brightness_rect_ = {};
        }

        if (sound.enabled) {
            const int avail_w = right_limit_x - kTrayGap - (clock_right_edge + kTrayGap);
            const int snd_w = std::min(kSoundPillWidth, avail_w);
            if (snd_w >= 24) {
                const int snd_x = right_limit_x - kTrayGap - snd_w;
                sound_rect_ = nao::model::Rect{snd_x, pill_y, snd_w, pill_h};
                draw_sound_pill(snd_x, snd_w, pill_y, pill_h, font_y, alpha_scale, sound.state);
                right_limit_x = snd_x;
            } else {
                sound_rect_ = {};
            }
        } else {
            sound_rect_ = {};
        }

        // App-contributed tray items sit left of sound/brightness/battery, growing to the right.
        struct MeasuredTray {
            const TopBarTrayItem* item;
            int w;
        };
        std::vector<MeasuredTray> visible_items;
        visible_items.reserve(tray_items_.size());
        int total_tray_w = 0;

        for (const auto& item : tray_items_) {
            if (!item.visible) {
                continue;
            }
            int w = item.width;
            if (w <= 0) {
                const float text_w = (font_atlas_ && font_atlas_->valid() && !item.label.empty())
                    ? font_atlas_->measure_text_width(item.label)
                    : static_cast<float>(item.label.size() * (font_h + 1));
                w = std::max(24, static_cast<int>(text_w) + 16);
            }
            total_tray_w += w;
            visible_items.push_back(MeasuredTray{&item, w});
        }

        if (!visible_items.empty()) {
            total_tray_w += kTrayGap * static_cast<int>(visible_items.size() - 1);
            const int min_left_x = clock_right_edge + kTrayGap;
            const int desired_start_x = right_limit_x - kTrayGap - total_tray_w;
            int cursor_x = std::max(min_left_x, desired_start_x);

            for (const auto& entry : visible_items) {
                const int draw_w = std::min(entry.w, std::max(0, right_limit_x - kTrayGap - cursor_x));
                if (draw_w <= 0) {
                    break;
                }
                draw_rect(
                    cursor_x,
                    pill_y,
                    draw_w,
                    pill_h,
                    entry.item->r,
                    entry.item->g,
                    entry.item->b,
                    0.92f * alpha_scale
                );
                if (!entry.item->label.empty() && draw_w >= 16) {
                    draw_text(
                        cursor_x + 8,
                        font_y,
                        entry.item->label,
                        RgbaColor{0.96f, 0.98f, 1.0f, 1.0f}
                    );
                }
                cursor_x += entry.w + kTrayGap;
            }
        }

        glUseProgram(0);
        glDisable(GL_BLEND);
    }

    void TopBar::cleanup() noexcept {
        font_atlas_.reset();
        if (vbo_ != 0) {
            glDeleteBuffers(1, &vbo_);
            vbo_ = 0;
        }
        if (rect_program_ != 0) {
            glDeleteProgram(rect_program_);
            rect_program_ = 0;
        }
    }
} // namespace nao::shell