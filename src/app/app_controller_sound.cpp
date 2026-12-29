#include "app/app_controller_sound.hpp"

#include <algorithm>
#include <iostream>
#include <string>

namespace nao::app {
    namespace {
        nao::model::Rect resolve_sound_pill_rect(const SoundOverlayContext& ctx) noexcept {
            if (ctx.top_bar != nullptr) {
                const auto r = ctx.top_bar->sound_rect();
                if (r.w > 0 && r.h > 0) {
                    return r;
                }
            }
            const int w = 92;
            const int h = 26;
            const int x = std::max(8, ctx.screen_w - w - 248);
            const int y = 5;
            return nao::model::Rect{x, y, w, h};
        }

        void mark_redraw(SoundOverlayContext& ctx) noexcept {
            if (ctx.needs_redraw != nullptr) {
                ctx.needs_redraw->store(true, std::memory_order_relaxed);
            }
        }
    } // namespace

    void sync_sound_popup_layout(SoundOverlayContext& ctx) {
        if (ctx.controller == nullptr || ctx.popup_layout == nullptr) {
            return;
        }
        const nao::model::Rect pill_rect = resolve_sound_pill_rect(ctx);
        const nao::model::Rect screen_bounds{0, 0, ctx.screen_w, ctx.screen_h};
        *ctx.popup_layout = nao::shell::SoundWidget::compute_popup_layout(
            pill_rect,
            screen_bounds,
            ctx.controller->state()
        );
    }

    bool handle_sound_pointer_move(SoundOverlayContext& ctx, double px, double py) {
        if (ctx.controller == nullptr) {
            return false;
        }
        sync_sound_popup_layout(ctx);

        const auto& st = ctx.controller->state();
        const nao::model::Rect pill_rect = resolve_sound_pill_rect(ctx);
        const bool over_pill = nao::shell::SoundWidget::hit_test_pill(pill_rect, px, py);
        const bool over_popup = st.popup_open &&
            ctx.popup_layout != nullptr &&
            nao::shell::SoundWidget::hit_test_popup(*ctx.popup_layout, px, py);

        const bool hover_changed = ctx.controller->set_hovered(over_pill || over_popup);

        if (st.dragging_volume && ctx.popup_layout != nullptr) {
            const int next_pct = nao::shell::SoundWidget::percent_from_track_x(ctx.popup_layout->track, px);
            ctx.controller->set_volume(next_pct, false);
            mark_redraw(ctx);
            return true;
        }

        if (hover_changed || over_popup) {
            mark_redraw(ctx);
        }
        return over_popup;
    }

    bool handle_sound_pointer_press(SoundOverlayContext& ctx, double px, double py) {
        if (ctx.controller == nullptr) {
            return false;
        }
        sync_sound_popup_layout(ctx);
        std::cout << "[snd] press at " << px << "," << py << "\n" << std::flush;

        const nao::model::Rect pill_rect = resolve_sound_pill_rect(ctx);
        if (nao::shell::SoundWidget::hit_test_pill(pill_rect, px, py)) {
            const bool next_open = !ctx.controller->state().popup_open;
            ctx.controller->set_popup_open(next_open);
            sync_sound_popup_layout(ctx);
            std::cout << "[snd] pill click -> popup_open=" << (next_open ? 1 : 0) << "\n" << std::flush;
            mark_redraw(ctx);
            return true;
        }

        const auto& st = ctx.controller->state();
        if (!st.popup_open || ctx.popup_layout == nullptr) {
            return false;
        }

        if (!nao::shell::SoundWidget::hit_test_popup(*ctx.popup_layout, px, py)) {
            ctx.controller->set_popup_open(false);
            mark_redraw(ctx);
            return false;
        }

        if (nao::shell::SoundWidget::hit_test_mute_button(*ctx.popup_layout, px, py)) {
            ctx.controller->toggle_mute();
            mark_redraw(ctx);
            return true;
        }

        const std::string clicked_device_id =
            nao::shell::SoundWidget::hit_test_device_row(*ctx.popup_layout, px, py);
        if (!clicked_device_id.empty()) {
            ctx.controller->set_active_device(clicked_device_id);
            mark_redraw(ctx);
            return true;
        }

        const auto& track = ctx.popup_layout->track;
        if (track.w > 0 &&
            px >= static_cast<double>(track.x - 6) &&
            px <= static_cast<double>(track.x + track.w + 6) &&
            py >= static_cast<double>(track.y - 10) &&
            py <= static_cast<double>(track.y + track.h + 10)) {
            ctx.controller->set_dragging_volume(true);
            ctx.controller->set_muted(false);
            const int next_pct = nao::shell::SoundWidget::percent_from_track_x(track, px);
            ctx.controller->set_volume(next_pct, false);
            mark_redraw(ctx);
            return true;
        }

        return true;
    }

    bool handle_sound_pointer_release(SoundOverlayContext& ctx) {
        if (ctx.controller == nullptr) {
            return false;
        }
        if (ctx.controller->state().dragging_volume) {
            ctx.controller->set_dragging_volume(false);
            ctx.controller->flush_volume_backend();
            mark_redraw(ctx);
            return true;
        }
        return false;
    }

    bool handle_sound_pointer_wheel(
        SoundOverlayContext& ctx,
        double delta_y,
        double px,
        double py
    ) {
        if (ctx.controller == nullptr) {
            return false;
        }
        sync_sound_popup_layout(ctx);

        const nao::model::Rect pill_rect = resolve_sound_pill_rect(ctx);
        const bool over_pill = nao::shell::SoundWidget::hit_test_pill(pill_rect, px, py);
        const bool over_popup = ctx.controller->state().popup_open &&
            ctx.popup_layout != nullptr &&
            nao::shell::SoundWidget::hit_test_popup(*ctx.popup_layout, px, py);

        if (!over_pill && !over_popup) {
            return false;
        }

        const int step = (delta_y > 0.0) ? 5 : -5;
        ctx.controller->set_muted(false);
        ctx.controller->step_volume(step);
        mark_redraw(ctx);
        return true;
    }

    void render_sound_popup(SoundOverlayContext& ctx) {
        if (ctx.controller == nullptr || ctx.shader == nullptr || *ctx.shader == nullptr ||
            ctx.popup_layout == nullptr) {
            return;
        }
        const auto& st = ctx.controller->state();
        if (!st.popup_open) {
            return;
        }
        sync_sound_popup_layout(ctx);
        nao::shell::SoundWidget::draw_popup(
            ctx.screen_w,
            ctx.screen_h,
            *ctx.popup_layout,
            **ctx.shader,
            st,
            ctx.font_atlas,
            1.0f
        );
    }
} // namespace nao::app