#include "render/cursor_renderer.hpp"
#include "render/cursor_shaders.hpp"
#include "render/geometry/cursor_mesh.hpp"
#include "render/gl_program.hpp"

#include <algorithm>

namespace nao::render {
    CursorRenderer::CursorRenderer(int screen_w, int screen_h)
        : screen_w_(std::max(0, screen_w)),
          screen_h_(std::max(0, screen_h)) {
        try {
            init_gl();
        } catch (...) {
            cleanup();
            throw;
        }
    }

    CursorRenderer::~CursorRenderer() {
        cleanup();
    }

    void CursorRenderer::set_screen_size(int screen_w, int screen_h) noexcept {
        screen_w_ = std::max(0, screen_w);
        screen_h_ = std::max(0, screen_h);
    }

    void CursorRenderer::set_visible(bool visible) noexcept {
        visible_ = visible;
    }

    void CursorRenderer::init_gl() {
        program_ = gl::link_program(
            shaders::kCursorVertexShader,
            shaders::kCursorFragmentShader,
            {},
            "CursorRenderer"
        );
        pos_loc_ = glGetAttribLocation(program_, "a_pos");
        color_loc_ = glGetUniformLocation(program_, "u_color");

        const float empty[24]{};
        glGenBuffers(1, &vbo_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferData(GL_ARRAY_BUFFER, sizeof(empty), empty, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    void CursorRenderer::draw(double x, double y) const {
        if (!visible_ || program_ == 0 || vbo_ == 0 || screen_w_ <= 0 || screen_h_ <= 0) {
            return;
        }

        gl::set_2d_overlay_state(true);

        glUseProgram(program_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);

        if (pos_loc_ >= 0) {
            glEnableVertexAttribArray(static_cast<GLuint>(pos_loc_));
            glVertexAttribPointer(
                static_cast<GLuint>(pos_loc_),
                2,
                GL_FLOAT,
                GL_FALSE,
                static_cast<GLsizei>(2 * sizeof(float)),
                reinterpret_cast<const void*>(0)
            );
        }

        const float fx = static_cast<float>(x);
        const float fy = static_cast<float>(y);

        // 1. Dark border/shadow pass
        const auto border = geometry::build_arrow_tris(fx - 1.0f, fy - 1.0f, 1.15f, screen_w_, screen_h_);
        if (color_loc_ >= 0) {
            glUniform4f(color_loc_, 0.04f, 0.05f, 0.08f, 0.92f);
        }
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(border), border.data());
        glDrawArrays(GL_TRIANGLES, 0, 12);

        // 2. Crisp foreground cursor pass
        const auto fill = geometry::build_arrow_tris(fx, fy, 1.0f, screen_w_, screen_h_);
        if (color_loc_ >= 0) {
            glUniform4f(color_loc_, 0.96f, 0.98f, 1.0f, 1.0f);
        }
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(fill), fill.data());
        glDrawArrays(GL_TRIANGLES, 0, 12);

        if (pos_loc_ >= 0) {
            glDisableVertexAttribArray(static_cast<GLuint>(pos_loc_));
        }
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glUseProgram(0);
        glDisable(GL_BLEND);
    }

    void CursorRenderer::cleanup() noexcept {
        if (vbo_ != 0) {
            glDeleteBuffers(1, &vbo_);
            vbo_ = 0;
        }
        if (program_ != 0) {
            glDeleteProgram(program_);
            program_ = 0;
        }
    }
} // namespace nao::render