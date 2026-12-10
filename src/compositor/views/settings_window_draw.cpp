#include "compositor/views/settings_window_draw.hpp"
#include "compositor/window_control_bar.hpp"
#include "render/gl_program.hpp"

#include <GLES2/gl2.h>
#include <algorithm>

namespace nao::shell {
    namespace {
        struct ScissorGuard {
            bool active = false;

            ScissorGuard(bool enabled, GLint x, GLint y, GLint w, GLint h) noexcept
                : active(enabled && w > 0 && h > 0) {
                if (active) {
                    glEnable(GL_SCISSOR_TEST);
                    glScissor(x, y, w, h);
                }
            }

            ~ScissorGuard() noexcept {
                if (active) {
                    glDisable(GL_SCISSOR_TEST);
                }
            }

            ScissorGuard(const ScissorGuard&) = delete;
            ScissorGuard& operator=(const ScissorGuard&) = delete;
        };

        template <typename Container, typename Fn>
        void for_each_ptr(const Container* items, Fn&& fn) {
            if (items == nullptr) {
                return;
            }
            for (const auto& item : *items) {
                if (item != nullptr) {
                    fn(*item);
                }
            }
        }
    } // namespace

    void draw_settings_window(int screen_w, int screen_h, const SettingsWindowRenderView& view) {
        if (!view.visible || view.bounds.w <= 0 || view.bounds.h <= 0 ||
            view.rect_shader == nullptr || !view.rect_shader->valid()) {
            return;
        }

        nao::render::gl::set_2d_overlay_state(true);

        const auto& shader = *view.rect_shader;
        auto draw_rect = [&](int x, int y, int w, int h, const RgbaColor& c) {
            shader.draw_rect(screen_w, screen_h, x, y, w, h, c);
        };

        draw_rect(view.bounds.x, view.bounds.y, view.bounds.w, view.bounds.h, view.panel_bg);
        draw_rect(view.bounds.x, view.bounds.y, view.nav_width, view.bounds.h, view.sidebar_bg);
        draw_rect(
            view.bounds.x + view.nav_width,
            view.bounds.y,
            std::max(0, view.bounds.w - view.nav_width),
            view.bounds.h,
            view.content_bg
        );

        draw_window_control_bar(
            screen_w,
            screen_h,
            view.bounds,
            shader,
            view.fullscreen,
            view.hovered_control_action,
            view.font_atlas,
            view.control_bar_style
        );

        if (view.nav_items != nullptr) {
            for (size_t i = 0; i < view.nav_items->size(); ++i) {
                const auto& nav = (*view.nav_items)[i];
                const bool is_active = (nav.page == view.active_page);
                const bool is_hovered = (static_cast<int>(i) == view.nav_hovered_index);

                if (is_active) {
                    draw_rect(nav.rect.x, nav.rect.y, nav.rect.w, nav.rect.h, view.nav_active_bg);
                    draw_rect(nav.rect.x, nav.rect.y + 6, 4, nav.rect.h - 12, view.accent_color);
                } else if (is_hovered) {
                    draw_rect(nav.rect.x, nav.rect.y, nav.rect.w, nav.rect.h, view.nav_hover_bg);
                }
            }
        }

        const int clip_top = view.content_pane_rect.y;
        const int clip_bottom = view.content_pane_rect.y + view.content_pane_rect.h;
        const GLint scissor_x = std::max(0, view.bounds.x + view.nav_width);
        const GLint scissor_w = std::max(0, view.bounds.w - view.nav_width);
        const GLint scissor_h = std::max(0, clip_bottom - clip_top);
        const GLint scissor_y = std::max(0, screen_h - clip_bottom);

        {
            ScissorGuard guard(true, scissor_x, scissor_y, scissor_w, scissor_h);
            if (view.rows != nullptr) {
                for (size_t i = 0; i < view.rows->size(); ++i) {
                    const auto& row = (*view.rows)[i];
                    if (!rect_overlaps_vertical_pane(row.rect, view.content_pane_rect)) {
                        continue;
                    }
                    const bool is_hovered = (static_cast<int>(i) == view.row_hovered_index);
                    draw_rect(
                        row.rect.x,
                        row.rect.y,
                        row.rect.w,
                        row.rect.h,
                        is_hovered ? view.row_hover_bg : view.row_bg
                    );
                }
            }

            for_each_ptr(view.widgets, [&](const ISettingsWidget& widget) {
                const auto& wb = widget.bounds();
                const auto* dd = dynamic_cast<const IDropdownOption*>(&widget);
                if (!rect_overlaps_vertical_pane(wb, view.content_pane_rect) && !(dd != nullptr && dd->is_open())) {
                    return;
                }
                if (dd != nullptr) {
                    dd->draw_base(screen_w, screen_h, shader);
                } else {
                    widget.draw(screen_w, screen_h, shader);
                }
            });
        }

        if (view.font_atlas != nullptr && view.font_atlas->valid()) {
            const float fh = static_cast<float>(view.font_atlas->pixel_height());

            if (view.nav_items != nullptr) {
                for (const auto& nav : *view.nav_items) {
                    const bool is_active = (nav.page == view.active_page);
                    const float tx = static_cast<float>(nav.rect.x + 16);
                    const float ty = static_cast<float>(nav.rect.y) + (static_cast<float>(nav.rect.h) - fh) * 0.5f;
                    view.font_atlas->draw_text(
                        screen_w,
                        screen_h,
                        nav.label,
                        tx,
                        ty,
                        is_active ? view.accent_color : view.text_color
                    );
                }
            }

            if (view.rows != nullptr) {
                ScissorGuard guard(true, scissor_x, scissor_y, scissor_w, scissor_h);
                for (const auto& row : *view.rows) {
                    if (!rect_overlaps_vertical_pane(row.rect, view.content_pane_rect)) {
                        continue;
                    }
                    const float ty = static_cast<float>(row.rect.y) + (static_cast<float>(row.rect.h) - fh) * 0.5f;
                    view.font_atlas->draw_text(
                        screen_w,
                        screen_h,
                        row.label,
                        static_cast<float>(row.rect.x + 14),
                        ty,
                        view.text_color,
                        true,
                        static_cast<float>(clip_top),
                        static_cast<float>(clip_bottom)
                    );

                    const float val_w = view.font_atlas->measure_text_width(row.value);
                    const float vx = static_cast<float>(row.rect.x + row.rect.w - 14) - val_w;
                    view.font_atlas->draw_text(
                        screen_w,
                        screen_h,
                        row.value,
                        vx,
                        ty,
                        view.value_color,
                        true,
                        static_cast<float>(clip_top),
                        static_cast<float>(clip_bottom)
                    );
                }
            }
        }

        if (view.max_scroll_y > 0 && view.scrollbar_track_rect.w > 0 && view.scrollbar_thumb_rect.w > 0) {
            ScissorGuard guard(true, scissor_x, scissor_y, scissor_w, scissor_h);
            draw_rect(
                view.scrollbar_track_rect.x,
                view.scrollbar_track_rect.y,
                view.scrollbar_track_rect.w,
                view.scrollbar_track_rect.h,
                view.row_bg
            );
            draw_rect(
                view.scrollbar_thumb_rect.x,
                view.scrollbar_thumb_rect.y,
                view.scrollbar_thumb_rect.w,
                view.scrollbar_thumb_rect.h,
                view.scrollbar_drag.active ? view.text_color : view.accent_color
            );
        }

        for_each_ptr(view.dropdowns, [&](const IDropdownOption& dd) {
            dd.draw_popup(screen_w, screen_h, shader);
        });

        const int b = std::max(1, view.border_thickness);
        draw_rect(view.bounds.x, view.bounds.y, view.bounds.w, b, view.border_color);
        draw_rect(view.bounds.x, view.bounds.y + view.bounds.h - b, view.bounds.w, b, view.border_color);
        draw_rect(view.bounds.x, view.bounds.y, b, view.bounds.h, view.border_color);
        draw_rect(view.bounds.x + view.bounds.w - b, view.bounds.y, b, view.bounds.h, view.border_color);
    }
} // namespace nao::shell