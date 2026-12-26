// src/render/cursor_renderer.cpp
#include "render/cursor_renderer.hpp"
#include "render/cursor_shaders.hpp"
#include "render/geometry/cursor_mesh.hpp"
#include "render/gl_program.hpp"

#include <algorithm>
#include <vector>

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

        constexpr std::size_t kInitialBytes = 256 * sizeof(float);
        glGenBuffers(1, &vbo_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(kInitialBytes), nullptr, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        vbo_capacity_bytes_ = kInitialBytes;
    }

    void CursorRenderer::upload_and_draw(
        const float* data,
        std::size_t float_count,
        GLsizei vertex_count
    ) const {
        if (data == nullptr || float_count == 0 || vertex_count <= 0) {
            return;
        }
        const std::size_t bytes = float_count * sizeof(float);
        if (bytes > vbo_capacity_bytes_) {
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(bytes), data, GL_DYNAMIC_DRAW);
            vbo_capacity_bytes_ = bytes;
        } else {
            glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(bytes), data);
        }
        glDrawArrays(GL_TRIANGLES, 0, vertex_count);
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

        if (style_ == CursorStyle::Arrow) {
            const auto border = geometry::build_arrow_tris(fx - 1.0f, fy - 1.0f, 1.15f, screen_w_, screen_h_);
            if (color_loc_ >= 0) {
                glUniform4f(color_loc_, 0.04f, 0.05f, 0.08f, 0.92f);
            }
            upload_and_draw(border.data(), border.size(), 12);

            const auto fill = geometry::build_arrow_tris(fx, fy, 1.0f, screen_w_, screen_h_);
            if (color_loc_ >= 0) {
                glUniform4f(color_loc_, 0.96f, 0.98f, 1.0f, 1.0f);
            }
            upload_and_draw(fill.data(), fill.size(), 12);
        } else {
            auto build_for_style = [&](float ox, float oy, float scale) -> std::vector<float> {
                switch (style_) {
                    case CursorStyle::ResizeHorizontal:
                        return geometry::build_resize_h_tris(ox, oy, scale, screen_w_, screen_h_);
                    case CursorStyle::ResizeVertical:
                        return geometry::build_resize_v_tris(ox, oy, scale, screen_w_, screen_h_);
                    case CursorStyle::ResizeDiagonalNWSE:
                        return geometry::build_resize_nwse_tris(ox, oy, scale, screen_w_, screen_h_);
                    case CursorStyle::ResizeDiagonalNESW:
                        return geometry::build_resize_nesw_tris(ox, oy, scale, screen_w_, screen_h_);
                    case CursorStyle::Arrow:
                        break;
                }
                return {};
            };

            const std::vector<float> shadow = build_for_style(fx + 1.0f, fy + 1.0f, 1.12f);
            if (color_loc_ >= 0) {
                glUniform4f(color_loc_, 0.04f, 0.05f, 0.08f, 0.92f);
            }
            upload_and_draw(shadow.data(), shadow.size(), static_cast<GLsizei>(shadow.size() / 2));

            const std::vector<float> fill = build_for_style(fx, fy, 1.0f);
            if (color_loc_ >= 0) {
                glUniform4f(color_loc_, 0.96f, 0.98f, 1.0f, 1.0f);
            }
            upload_and_draw(fill.data(), fill.size(), static_cast<GLsizei>(fill.size() / 2));
        }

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
        vbo_capacity_bytes_ = 0;
        if (program_ != 0) {
            glDeleteProgram(program_);
            program_ = 0;
        }
    }
} // namespace nao::render