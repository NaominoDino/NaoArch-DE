#include "compositor/views/settings_window_shader.hpp"
#include "render/gl_program.hpp"

namespace nao::shell {
    namespace {
    constexpr const char* kRectVertexShader = R"(
        attribute vec2 a_pos;
        void main() {
            gl_Position = vec4(a_pos, 0.0, 1.0);
        }
    )";

    constexpr const char* kRectFragmentShader = R"(
        precision mediump float;
        uniform vec4 u_color;
        void main() {
            gl_FragColor = u_color;
        }
    )";
    } // namespace

    SettingsWindowShader::SettingsWindowShader() {
        program_ = nao::render::gl::try_link_program(
            kRectVertexShader,
            kRectFragmentShader,
            {{0, "a_pos"}},
            "SettingsWindowShader"
        );
        if (program_ != 0) {
            color_loc_ = glGetUniformLocation(program_, "u_color");
        }
    }

    SettingsWindowShader::~SettingsWindowShader() {
        if (program_ != 0) {
            glDeleteProgram(program_);
            program_ = 0;
        }
    }

    void SettingsWindowShader::draw_rect(
        int screen_w,
        int screen_h,
        int x,
        int y,
        int w,
        int h,
        const RgbaColor& color
    ) const {
        if (screen_w <= 0 || screen_h <= 0 || w <= 0 || h <= 0 || program_ == 0) {
            return;
        }

        const auto quad = nao::render::gl::build_screen_quad(
            screen_w,
            screen_h,
            static_cast<float>(x),
            static_cast<float>(y),
            static_cast<float>(w),
            static_cast<float>(h)
        );

        glUseProgram(program_);
        if (color_loc_ >= 0) {
            glUniform4f(color_loc_, color.r, color.g, color.b, color.a);
        }

        GLuint vbo = 0;
        glGenBuffers(1, &vbo);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad.data(), GL_STREAM_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glDisableVertexAttribArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glDeleteBuffers(1, &vbo);
    }
} // namespace nao::shell