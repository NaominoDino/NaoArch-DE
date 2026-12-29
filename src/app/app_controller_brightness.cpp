#include "app/app_controller_brightness.hpp"

#include <GLES2/gl2.h>
#include <iostream>

namespace nao::app {
    void sync_brightness_popup_layout(BrightnessOverlayContext& ctx) {
        if (ctx.controller == nullptr || ctx.popup_layout == nullptr) {
            return;
        }
        if (!ctx.controller->state().popup_open || ctx.top_bar == nullptr) {
            *ctx.popup_layout = {};
            return;
        }
        *ctx.popup_layout = nao::shell::BrightnessWidget::compute_popup_layout(
            ctx.top_bar->brightness_rect(),
            nao::model::Rect{0, 0, ctx.screen_w, ctx.screen_h},
            ctx.controller->percent()
        );
    }

    bool handle_brightness_pointer_move(BrightnessOverlayContext& ctx, double px, double py) {
        if (ctx.controller == nullptr || ctx.popup_layout == nullptr) {
            return false;
        }

        const nao::model::BrightnessState st = ctx.controller->state();
        if (st.dragging) {
            const int next_pct = nao::shell::BrightnessWidget::percent_from_track_x(
                ctx.popup_layout->track,
                px
            );
            ctx.controller->set_percent(next_pct);
            sync_brightness_popup_layout(ctx);
            if (ctx.needs_redraw != nullptr) {
                ctx.needs_redraw->store(true, std::memory_order_relaxed);
            }
            return true;
        }

        const bool hovered = ctx.top_bar != nullptr &&
            nao::shell::BrightnessWidget::hit_test_pill(ctx.top_bar->brightness_rect(), px, py);
        if (hovered != st.hovered) {
            ctx.controller->set_hovered(hovered);
            if (ctx.needs_redraw != nullptr) {
                ctx.needs_redraw->store(true, std::memory_order_relaxed);
            }
        }

        const bool over_popup = st.popup_open &&
            nao::shell::BrightnessWidget::hit_test_popup(*ctx.popup_layout, px, py);
        if (over_popup && ctx.needs_redraw != nullptr) {
            ctx.needs_redraw->store(true, std::memory_order_relaxed);
        }
        return over_popup;
    }

    bool handle_brightness_pointer_press(BrightnessOverlayContext& ctx, double px, double py) {
        if (ctx.controller == nullptr || ctx.popup_layout == nullptr) {
            return false;
        }

        const nao::model::BrightnessState st = ctx.controller->state();
        const nao::model::Rect pill = ctx.top_bar != nullptr
            ? ctx.top_bar->brightness_rect()
            : nao::model::Rect{};

        if (nao::shell::BrightnessWidget::hit_test_pill(pill, px, py)) {
            ctx.controller->set_dragging(false);
            ctx.controller->toggle_popup();
            sync_brightness_popup_layout(ctx);
            const auto next_st = ctx.controller->state();
            std::cout << "[bri] pill click -> popup_open=" << next_st.popup_open
                      << " pill=(" << pill.x << "," << pill.y << "," << pill.w << "," << pill.h << ")"
                      << " panel=(" << ctx.popup_layout->panel.x << ","
                      << ctx.popup_layout->panel.y << ","
                      << ctx.popup_layout->panel.w << ","
                      << ctx.popup_layout->panel.h << ")\n" << std::flush;
            if (ctx.needs_redraw != nullptr) {
                ctx.needs_redraw->store(true, std::memory_order_relaxed);
            }
            return true;
        }

        if (st.popup_open) {
            if (nao::shell::BrightnessWidget::hit_test_popup(*ctx.popup_layout, px, py)) {
                ctx.controller->set_dragging(true);
                const int next_pct = nao::shell::BrightnessWidget::percent_from_track_x(
                    ctx.popup_layout->track,
                    px
                );
                ctx.controller->set_percent(next_pct);
                sync_brightness_popup_layout(ctx);
                if (ctx.needs_redraw != nullptr) {
                    ctx.needs_redraw->store(true, std::memory_order_relaxed);
                }
                return true;
            }
            ctx.controller->set_dragging(false);
            ctx.controller->set_popup_open(false);
            sync_brightness_popup_layout(ctx);
            if (ctx.needs_redraw != nullptr) {
                ctx.needs_redraw->store(true, std::memory_order_relaxed);
            }
        }
        return false;
    }

    bool handle_brightness_pointer_release(BrightnessOverlayContext& ctx) {
        if (ctx.controller == nullptr || !ctx.controller->state().dragging) {
            return false;
        }
        ctx.controller->set_dragging(false);
        if (ctx.needs_redraw != nullptr) {
            ctx.needs_redraw->store(true, std::memory_order_relaxed);
        }
        return true;
    }

    bool handle_brightness_pointer_wheel(
        BrightnessOverlayContext& ctx,
        double delta_y,
        double px,
        double py
    ) {
        if (ctx.controller == nullptr || ctx.popup_layout == nullptr) {
            return false;
        }
        const nao::model::Rect pill = ctx.top_bar != nullptr
            ? ctx.top_bar->brightness_rect()
            : nao::model::Rect{};
        const bool over_pill = nao::shell::BrightnessWidget::hit_test_pill(pill, px, py);
        const bool over_popup = ctx.controller->state().popup_open &&
            nao::shell::BrightnessWidget::hit_test_popup(*ctx.popup_layout, px, py);
        if (!over_pill && !over_popup) {
            return false;
        }
        ctx.controller->step_percent(delta_y > 0.0 ? 5 : -5);
        sync_brightness_popup_layout(ctx);
        if (ctx.needs_redraw != nullptr) {
            ctx.needs_redraw->store(true, std::memory_order_relaxed);
        }
        return true;
    }

    void render_brightness_popup(BrightnessOverlayContext& ctx) {
        if (ctx.controller == nullptr || ctx.popup_layout == nullptr) {
            return;
        }

        nao::shell::TopBarBrightnessView bri_view{};
        bri_view.enabled = true;
        bri_view.state = ctx.controller->state();
        if (!bri_view.state.popup_open) {
            return;
        }

        sync_brightness_popup_layout(ctx);
        glViewport(0, 0, ctx.screen_w, ctx.screen_h);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_SCISSOR_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        if (ctx.shader != nullptr && *ctx.shader != nullptr && (*ctx.shader)->valid()) {
            nao::shell::BrightnessWidget::draw_popup(
                ctx.screen_w,
                ctx.screen_h,
                *ctx.popup_layout,
                **ctx.shader,
                bri_view.state,
                ctx.font_atlas,
                1.0f
            );
            const GLenum err = glGetError();
            if (err != GL_NO_ERROR) {
                static bool logged_gl_err = false;
                if (!logged_gl_err) {
                    logged_gl_err = true;
                    std::cerr << "[bri] GL error after draw_popup: 0x" << std::hex << err
                              << std::dec << "\n" << std::flush;
                }
            }
        } else {
            static bool logged_invalid_shader = false;
            if (!logged_invalid_shader) {
                logged_invalid_shader = true;
                std::cerr << "[bri] brightness_popup_shader_ invalid; check SettingsWindowShader ctor/GL ctx\n"
                          << std::flush;
            }
        }
    }
} // namespace nao::app