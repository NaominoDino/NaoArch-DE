#include "shell/bottom_bar/bottom_bar_painter.hpp"
#include "render/gl_program.hpp"
#include "shell/bottom_bar/bottom_bar_shaders.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace nao::shell {
    BottomBarPainter::BottomBarPainter(int screen_w, int screen_h, const BottomBarConfig& config)
        : screen_w_(screen_w), screen_h_(screen_h), config_(config) {
        try {
            init_shaders();
            init_quad();
        } catch (...) {
            cleanup();
            throw;
        }
    }

    BottomBarPainter::~BottomBarPainter() {
        cleanup();
    }

    void BottomBarPainter::set_screen_size(int screen_w, int screen_h) noexcept {
        screen_w_ = screen_w;
        screen_h_ = screen_h;
    }

    void BottomBarPainter::set_config(const BottomBarConfig& config) noexcept {
        config_ = config;
    }

    void BottomBarPainter::init_shaders() {
        rect_program_ = nao::render::gl::try_link_program(
            shaders::kRectVertexShader,
            shaders::kRectFragmentShader,
            {},
            "BottomBarRect"
        );
        if (rect_program_ == 0) {
            throw std::runtime_error("BottomBarPainter: failed to link rect shader program");
        }
        rect_pos_loc_ = glGetAttribLocation(rect_program_, "a_pos");
        rect_color_loc_ = glGetUniformLocation(rect_program_, "u_color");

        tex_program_ = nao::render::gl::try_link_program(
            shaders::kIconVertexShader,
            shaders::kIconFragmentShader,
            {},
            "BottomBarIcon"
        );
        if (tex_program_ == 0) {
            throw std::runtime_error("BottomBarPainter: failed to link icon shader program");
        }
        tex_pos_loc_ = glGetAttribLocation(tex_program_, "a_pos");
        tex_uv_loc_ = glGetAttribLocation(tex_program_, "a_uv");
        tex_sampler_loc_ = glGetUniformLocation(tex_program_, "u_tex");
    }

    void BottomBarPainter::init_quad() {
        const float empty[24]{};
        glGenBuffers(1, &vbo_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferData(GL_ARRAY_BUFFER, sizeof(empty), empty, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    void BottomBarPainter::begin_overlay() const {
        nao::render::gl::set_2d_overlay_state(true);
    }

    void BottomBarPainter::end_overlay() const {
        glUseProgram(0);
        glDisable(GL_BLEND);
    }

    void BottomBarPainter::draw_rect(int x, int y, int w, int h, const RgbaColor& color) const {
        draw_rect(x, y, w, h, color.r, color.g, color.b, color.a);
    }

    void BottomBarPainter::draw_rect(int x, int y, int w, int h, float r, float g, float b, float a) const {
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

    void BottomBarPainter::draw_colored_vertices(
        GLenum mode,
        const std::vector<float>& verts,
        GLsizei vertex_count,
        const RgbaColor& color
    ) const {
        if (rect_program_ == 0 || rect_pos_loc_ < 0 || verts.empty() || vertex_count <= 0) {
            return;
        }

        GLuint temp_vbo = 0;
        glGenBuffers(1, &temp_vbo);
        glBindBuffer(GL_ARRAY_BUFFER, temp_vbo);
        glBufferData(
            GL_ARRAY_BUFFER,
            static_cast<GLsizeiptr>(verts.size() * sizeof(float)),
            verts.data(),
            GL_STREAM_DRAW
        );

        glUseProgram(rect_program_);
        if (rect_color_loc_ >= 0) {
            glUniform4f(rect_color_loc_, color.r, color.g, color.b, color.a);
        }

        const GLuint attr = static_cast<GLuint>(rect_pos_loc_);
        glEnableVertexAttribArray(attr);
        glVertexAttribPointer(attr, 2, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(2 * sizeof(float)), nullptr);

        glDrawArrays(mode, 0, vertex_count);

        glDisableVertexAttribArray(attr);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glDeleteBuffers(1, &temp_vbo);
    }

    void BottomBarPainter::draw_circle_fill(float cx, float cy, float radius, const RgbaColor& color) const {
        if (screen_w_ <= 0 || screen_h_ <= 0 || radius <= 0.0f) {
            return;
        }

        const int segs = std::max(8, config_.circle_segments);
        std::vector<float> verts;
        verts.reserve(static_cast<size_t>(segs + 2) * 2);

        auto push_pt = [&](float px, float py) {
            verts.push_back(nao::render::gl::to_ndc_x(px, screen_w_));
            verts.push_back(nao::render::gl::to_ndc_y(py, screen_h_));
        };

        push_pt(cx, cy);
        constexpr float kTwoPi = 6.28318530718f;
        for (int i = 0; i <= segs; ++i) {
            const float angle = (kTwoPi * static_cast<float>(i)) / static_cast<float>(segs);
            push_pt(cx + std::cos(angle) * radius, cy + std::sin(angle) * radius);
        }

        draw_colored_vertices(GL_TRIANGLE_FAN, verts, segs + 2, color);
    }

    void BottomBarPainter::draw_circle_ring(
        float cx,
        float cy,
        float radius,
        float thickness,
        const RgbaColor& color,
        float start_angle,
        float sweep_angle
    ) const {
        if (screen_w_ <= 0 || screen_h_ <= 0 || radius <= 0.0f || thickness <= 0.0f) {
            return;
        }

        const float inner_r = std::max(0.0f, radius - thickness * 0.5f);
        const float outer_r = radius + thickness * 0.5f;
        const int segs = std::max(8, config_.circle_segments);

        std::vector<float> verts;
        verts.reserve(static_cast<size_t>(segs + 1) * 4);

        auto push_pt = [&](float px, float py) {
            verts.push_back(nao::render::gl::to_ndc_x(px, screen_w_));
            verts.push_back(nao::render::gl::to_ndc_y(py, screen_h_));
        };

        for (int i = 0; i <= segs; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(segs);
            const float angle = start_angle + sweep_angle * t;
            const float cos_a = std::cos(angle);
            const float sin_a = std::sin(angle);

            push_pt(cx + cos_a * inner_r, cy + sin_a * inner_r);
            push_pt(cx + cos_a * outer_r, cy + sin_a * outer_r);
        }

        draw_colored_vertices(GL_TRIANGLE_STRIP, verts, (segs + 1) * 2, color);
    }

    void BottomBarPainter::draw_hover_corners(const nao::model::Rect& rect, int pad) const {
        if (config_.shape == SlotShape::Circle) {
            const float cx = static_cast<float>(rect.x) + static_cast<float>(rect.w) * 0.5f;
            const float cy = static_cast<float>(rect.y) + static_cast<float>(rect.h) * 0.5f;
            const float radius = static_cast<float>(std::min(rect.w, rect.h)) * 0.5f + static_cast<float>(pad);
            const float thickness = static_cast<float>(std::max(1, config_.corner_thickness));

            constexpr float kQuarter = 1.57079632679f;
            constexpr float kArcSweep = 0.65f;
            constexpr float kOffsets[4] = {
                -0.325f,
                kQuarter - 0.325f,
                2.0f * kQuarter - 0.325f,
                3.0f * kQuarter - 0.325f,
            };

            for (float start : kOffsets) {
                draw_circle_ring(cx, cy, radius, thickness, config_.corner_color, start, kArcSweep);
            }
            return;
        }

        const int x0 = rect.x - pad;
        const int y0 = rect.y - pad;
        const int x1 = rect.x + rect.w + pad;
        const int y1 = rect.y + rect.h + pad;

        const int len = std::min({config_.corner_length, (x1 - x0) / 2, (y1 - y0) / 2});
        const int t = std::max(1, config_.corner_thickness);
        const auto& c = config_.corner_color;

        draw_rect(x0, y0, len, t, c);
        draw_rect(x0, y0, t, len, c);

        draw_rect(x1 - len, y0, len, t, c);
        draw_rect(x1 - t, y0, t, len, c);

        draw_rect(x0, y1 - t, len, t, c);
        draw_rect(x0, y1 - len, t, len, c);

        draw_rect(x1 - len, y1 - t, len, t, c);
        draw_rect(x1 - t, y1 - len, t, len, c);
    }

    void BottomBarPainter::draw_box_outline(const nao::model::Rect& rect, int thickness, const RgbaColor& c) const {
        const int t = std::max(1, thickness);
        draw_rect(rect.x, rect.y, rect.w, t, c);
        draw_rect(rect.x, rect.y + rect.h - t, rect.w, t, c);
        draw_rect(rect.x, rect.y, t, rect.h, c);
        draw_rect(rect.x + rect.w - t, rect.y, t, rect.h, c);
    }

    void BottomBarPainter::draw_icon(int x, int y, int w, int h, GLuint texture) const {
        if (tex_program_ == 0 || vbo_ == 0 || texture == 0 || screen_w_ <= 0 || screen_h_ <= 0 || w <= 0 || h <= 0) {
            return;
        }

        const float x0 = nao::render::gl::to_ndc_x(static_cast<float>(x), screen_w_);
        const float x1 = nao::render::gl::to_ndc_x(static_cast<float>(x + w), screen_w_);
        const float y_top = nao::render::gl::to_ndc_y(static_cast<float>(y), screen_h_);
        const float y_bot = nao::render::gl::to_ndc_y(static_cast<float>(y + h), screen_h_);

        const float verts[] = {
            x0, y_top, 0.0f, 0.0f,
            x0, y_bot, 0.0f, 1.0f,
            x1, y_bot, 1.0f, 1.0f,

            x0, y_top, 0.0f, 0.0f,
            x1, y_bot, 1.0f, 1.0f,
            x1, y_top, 1.0f, 0.0f,
        };

        glUseProgram(tex_program_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        if (tex_sampler_loc_ >= 0) {
            glUniform1i(tex_sampler_loc_, 0);
        }

        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);

        constexpr GLsizei stride = static_cast<GLsizei>(4 * sizeof(float));
        if (tex_pos_loc_ >= 0) {
            glEnableVertexAttribArray(static_cast<GLuint>(tex_pos_loc_));
            glVertexAttribPointer(
                static_cast<GLuint>(tex_pos_loc_),
                2,
                GL_FLOAT,
                GL_FALSE,
                stride,
                reinterpret_cast<const void*>(0)
            );
        }
        if (tex_uv_loc_ >= 0) {
            glEnableVertexAttribArray(static_cast<GLuint>(tex_uv_loc_));
            glVertexAttribPointer(
                static_cast<GLuint>(tex_uv_loc_),
                2,
                GL_FLOAT,
                GL_FALSE,
                stride,
                reinterpret_cast<const void*>(2 * sizeof(float))
            );
        }

        glDrawArrays(GL_TRIANGLES, 0, 6);

        if (tex_pos_loc_ >= 0) {
            glDisableVertexAttribArray(static_cast<GLuint>(tex_pos_loc_));
        }
        if (tex_uv_loc_ >= 0) {
            glDisableVertexAttribArray(static_cast<GLuint>(tex_uv_loc_));
        }
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    void BottomBarPainter::cleanup() noexcept {
        if (vbo_ != 0) {
            glDeleteBuffers(1, &vbo_);
            vbo_ = 0;
        }
        if (tex_program_ != 0) {
            glDeleteProgram(tex_program_);
            tex_program_ = 0;
        }
        if (rect_program_ != 0) {
            glDeleteProgram(rect_program_);
            rect_program_ = 0;
        }
    }
} // namespace nao::shell