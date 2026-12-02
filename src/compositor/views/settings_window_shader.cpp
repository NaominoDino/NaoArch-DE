#include "compositor/views/settings_window_shader.hpp"
#include <iostream>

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

    GLuint compile_shader(GLenum type, const char* src) {
        const GLuint shader = glCreateShader(type);
        glShaderSource(shader, 1, &src, nullptr);
        glCompileShader(shader);

        GLint ok = GL_FALSE;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[512]{};
            glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
            std::cerr << "SettingsWindowShader compile error: " << log << "\n";
            glDeleteShader(shader);
            return 0;
        }
        return shader;
    }

    GLuint create_rect_program() {
        const GLuint vs = compile_shader(GL_VERTEX_SHADER, kRectVertexShader);
        const GLuint fs = compile_shader(GL_FRAGMENT_SHADER, kRectFragmentShader);
        if (!vs || !fs) {
            if (vs) glDeleteShader(vs);
            if (fs) glDeleteShader(fs);
            return 0;
        }

        const GLuint prog = glCreateProgram();
        glAttachShader(prog, vs);
        glAttachShader(prog, fs);
        glBindAttribLocation(prog, 0, "a_pos");
        glLinkProgram(prog);

        glDeleteShader(vs);
        glDeleteShader(fs);

        GLint linked = GL_FALSE;
        glGetProgramiv(prog, GL_LINK_STATUS, &linked);
        if (!linked) {
            char log[512]{};
            glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
            std::cerr << "SettingsWindowShader link error: " << log << "\n";
            glDeleteProgram(prog);
            return 0;
        }
        return prog;
    }

    } // namespace

    SettingsWindowShader::SettingsWindowShader() {
        program_ = create_rect_program();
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

        const float x0 = (static_cast<float>(x) / static_cast<float>(screen_w)) * 2.0f - 1.0f;
        const float x1 = (static_cast<float>(x + w) / static_cast<float>(screen_w)) * 2.0f - 1.0f;
        const float y_top = 1.0f - (static_cast<float>(y) / static_cast<float>(screen_h)) * 2.0f;
        const float y_bot = 1.0f - (static_cast<float>(y + h) / static_cast<float>(screen_h)) * 2.0f;

        const float quad[] = {
            x0, y_top,
            x0, y_bot,
            x1, y_bot,

            x0, y_top,
            x1, y_bot,
            x1, y_top,
        };

        glUseProgram(program_);
        if (color_loc_ >= 0) {
            glUniform4f(color_loc_, color.r, color.g, color.b, color.a);
        }

        GLuint vbo = 0;
        glGenBuffers(1, &vbo);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STREAM_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glDisableVertexAttribArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glDeleteBuffers(1, &vbo);
    }
} // namespace nao::shell