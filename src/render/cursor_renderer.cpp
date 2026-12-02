#include "render/cursor_renderer.hpp"
#include "render/cursor_shaders.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <string>

namespace nao::render {
    namespace {

    GLuint compile_shader(GLenum type, const char* src) {
        GLuint shader = glCreateShader(type);
        if (shader == 0) {
            throw std::runtime_error("CursorRenderer: glCreateShader failed");
        }
        glShaderSource(shader, 1, &src, nullptr);
        glCompileShader(shader);

        GLint compiled = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
        if (!compiled) {
            char log[512]{};
            glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
            glDeleteShader(shader);
            throw std::runtime_error(std::string("CursorRenderer: shader compile error: ") + log);
        }
        return shader;
    }

    GLuint link_program(const char* vs_src, const char* fs_src) {
        GLuint vs = compile_shader(GL_VERTEX_SHADER, vs_src);
        GLuint fs = 0;
        try {
            fs = compile_shader(GL_FRAGMENT_SHADER, fs_src);
        } catch (...) {
            glDeleteShader(vs);
            throw;
        }

        GLuint prog = glCreateProgram();
        if (prog == 0) {
            glDeleteShader(fs);
            glDeleteShader(vs);
            throw std::runtime_error("CursorRenderer: glCreateProgram failed");
        }

        glAttachShader(prog, vs);
        glAttachShader(prog, fs);
        glLinkProgram(prog);

        glDeleteShader(vs);
        glDeleteShader(fs);

        GLint linked = 0;
        glGetProgramiv(prog, GL_LINK_STATUS, &linked);
        if (!linked) {
            char log[512]{};
            glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
            glDeleteProgram(prog);
            throw std::runtime_error(std::string("CursorRenderer: program link error: ") + log);
        }
        return prog;
    }

    float to_ndc_x(float px, int screen_w) noexcept {
        return (px / static_cast<float>(screen_w)) * 2.0f - 1.0f;
    }

    float to_ndc_y(float py, int screen_h) noexcept {
        return 1.0f - (py / static_cast<float>(screen_h)) * 2.0f;
    }

    // Builds a pointer arrow polygon (tip at (ox, oy)) split into 4 triangles (12 vertices).
    std::array<float, 24> build_arrow_tris(float ox, float oy, float scale, int screen_w, int screen_h) noexcept {
        const float pts[7][2] = {
            {ox + 0.0f * scale,  oy + 0.0f * scale},
            {ox + 0.0f * scale,  oy + 18.0f * scale},
            {ox + 5.0f * scale,  oy + 14.0f * scale},
            {ox + 9.0f * scale,  oy + 22.0f * scale},
            {ox + 12.0f * scale, oy + 20.0f * scale},
            {ox + 8.0f * scale,  oy + 12.0f * scale},
            {ox + 13.0f * scale, oy + 12.0f * scale},
        };

        const int tri_idx[12] = {
            0, 1, 2,
            0, 2, 6,
            2, 3, 4,
            2, 4, 5,
        };

        std::array<float, 24> out{};
        for (int i = 0; i < 12; ++i) {
            const int idx = tri_idx[i];
            out[static_cast<size_t>(i * 2 + 0)] = to_ndc_x(pts[idx][0], screen_w);
            out[static_cast<size_t>(i * 2 + 1)] = to_ndc_y(pts[idx][1], screen_h);
        }
        return out;
    }

    } // namespace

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
        program_ = link_program(
            shaders::kCursorVertexShader,
            shaders::kCursorFragmentShader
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

        glDisable(GL_DEPTH_TEST);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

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
        const auto border = build_arrow_tris(fx - 1.0f, fy - 1.0f, 1.15f, screen_w_, screen_h_);
        if (color_loc_ >= 0) {
            glUniform4f(color_loc_, 0.04f, 0.05f, 0.08f, 0.92f);
        }
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(border), border.data());
        glDrawArrays(GL_TRIANGLES, 0, 12);

        // 2. Crisp foreground cursor pass
        const auto fill = build_arrow_tris(fx, fy, 1.0f, screen_w_, screen_h_);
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