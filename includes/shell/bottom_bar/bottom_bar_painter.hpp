#pragma once

#include "model/shell_layout.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"

#include <GLES2/gl2.h>
#include <vector>

namespace nao::shell {
    class BottomBarPainter final {
    public:
        BottomBarPainter(int screen_w, int screen_h, const BottomBarConfig& config);
        ~BottomBarPainter();

        BottomBarPainter(const BottomBarPainter&) = delete;
        BottomBarPainter& operator=(const BottomBarPainter&) = delete;
        BottomBarPainter(BottomBarPainter&&) = delete;
        BottomBarPainter& operator=(BottomBarPainter&&) = delete;

        void set_screen_size(int screen_w, int screen_h) noexcept;
        void set_config(const BottomBarConfig& config) noexcept;

        [[nodiscard]] bool ready() const noexcept { return rect_program_ != 0 && vbo_ != 0; }

        void begin_overlay() const;
        void end_overlay() const;

        void draw_rect(int x, int y, int w, int h, const RgbaColor& color) const;
        void draw_rect(int x, int y, int w, int h, float r, float g, float b, float a) const;
        void draw_circle_fill(float cx, float cy, float radius, const RgbaColor& color) const;
        void draw_circle_ring(
            float cx,
            float cy,
            float radius,
            float thickness,
            const RgbaColor& color,
            float start_angle = 0.0f,
            float sweep_angle = 6.28318530718f
        ) const;
        void draw_hover_corners(const nao::model::Rect& rect, int pad) const;
        void draw_box_outline(const nao::model::Rect& rect, int thickness, const RgbaColor& color) const;
        void draw_icon(int x, int y, int w, int h, GLuint texture) const;

    private:
        void init_shaders();
        void init_quad();
        void draw_colored_vertices(
            GLenum mode,
            const std::vector<float>& verts,
            GLsizei vertex_count,
            const RgbaColor& color
        ) const;
        void cleanup() noexcept;

        int screen_w_ = 0;
        int screen_h_ = 0;
        BottomBarConfig config_;

        GLuint rect_program_ = 0;
        GLint rect_pos_loc_ = -1;
        GLint rect_color_loc_ = -1;

        GLuint tex_program_ = 0;
        GLint tex_pos_loc_ = -1;
        GLint tex_uv_loc_ = -1;
        GLint tex_sampler_loc_ = -1;

        GLuint vbo_ = 0;
    };
} // namespace nao::shell