#include "render/gl_program.hpp"

#include <iostream>
#include <stdexcept>

namespace nao::render::gl {
    namespace {
    void delete_pair(GLuint a, GLuint b) noexcept {
        if (a != 0) glDeleteShader(a);
        if (b != 0) glDeleteShader(b);
    }
    } // namespace

    GLuint try_compile_shader(GLenum type, const char* src, const char* tag) noexcept {
        const GLuint shader = glCreateShader(type);
        if (shader == 0) {
            std::cerr << tag << ": glCreateShader failed\n";
            return 0;
        }

        glShaderSource(shader, 1, &src, nullptr);
        glCompileShader(shader);

        GLint ok = GL_FALSE;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[512]{};
            glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
            std::cerr << tag << ": shader compile error: " << log << "\n";
            glDeleteShader(shader);
            return 0;
        }
        return shader;
    }

    GLuint try_link_program(
        const char* vs_src,
        const char* fs_src,
        std::initializer_list<AttribBinding> attribs,
        const char* tag
    ) {
        const GLuint vs = try_compile_shader(GL_VERTEX_SHADER, vs_src, tag);
        const GLuint fs = try_compile_shader(GL_FRAGMENT_SHADER, fs_src, tag);
        if (vs == 0 || fs == 0) {
            delete_pair(vs, fs);
            return 0;
        }

        const GLuint prog = glCreateProgram();
        if (prog == 0) {
            std::cerr << tag << ": glCreateProgram failed\n";
            delete_pair(vs, fs);
            return 0;
        }

        glAttachShader(prog, vs);
        glAttachShader(prog, fs);
        for (const auto& [index, name] : attribs) {
            if (name != nullptr) {
                glBindAttribLocation(prog, index, name);
            }
        }
        glLinkProgram(prog);

        delete_pair(vs, fs);

        GLint linked = GL_FALSE;
        glGetProgramiv(prog, GL_LINK_STATUS, &linked);
        if (!linked) {
            char log[512]{};
            glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
            std::cerr << tag << ": program link error: " << log << "\n";
            glDeleteProgram(prog);
            return 0;
        }
        return prog;
    }

    GLuint compile_shader(GLenum type, const char* src, const char* tag) {
        const GLuint shader = glCreateShader(type);
        if (shader == 0) {
            throw std::runtime_error(std::string(tag) + ": glCreateShader failed");
        }

        glShaderSource(shader, 1, &src, nullptr);
        glCompileShader(shader);

        GLint compiled = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
        if (!compiled) {
            char log[512]{};
            glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
            glDeleteShader(shader);
            throw std::runtime_error(std::string(tag) + ": shader compile error: " + log);
        }
        return shader;
    }

    GLuint link_program(
        const char* vs_src,
        const char* fs_src,
        std::initializer_list<AttribBinding> attribs,
        const char* tag
    ) {
        const GLuint vs = compile_shader(GL_VERTEX_SHADER, vs_src, tag);
        GLuint fs = 0;
        try {
            fs = compile_shader(GL_FRAGMENT_SHADER, fs_src, tag);
        } catch (...) {
            glDeleteShader(vs);
            throw;
        }

        GLuint prog = 0;
        try {
            prog = glCreateProgram();
            if (prog == 0) {
                throw std::runtime_error(std::string(tag) + ": glCreateProgram failed");
            }

            glAttachShader(prog, vs);
            glAttachShader(prog, fs);
            for (const auto& [index, name] : attribs) {
                if (name != nullptr) {
                    glBindAttribLocation(prog, index, name);
                }
            }
            glLinkProgram(prog);

            GLint linked = 0;
            glGetProgramiv(prog, GL_LINK_STATUS, &linked);
            if (!linked) {
                char log[512]{};
                glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
                glDeleteProgram(prog);
                throw std::runtime_error(std::string(tag) + ": program link error: " + log);
            }
        } catch (...) {
            delete_pair(vs, fs);
            throw;
        }

        delete_pair(vs, fs);
        return prog;
    }

    std::array<float, 12> build_screen_quad(
        int screen_w,
        int screen_h,
        float x,
        float y,
        float w,
        float h
    ) noexcept {
        const float x0 = to_ndc_x(x, screen_w);
        const float x1 = to_ndc_x(x + w, screen_w);
        const float y_top = to_ndc_y(y, screen_h);
        const float y_bot = to_ndc_y(y + h, screen_h);

        return {
            x0, y_top,
            x0, y_bot,
            x1, y_bot,

            x0, y_top,
            x1, y_bot,
            x1, y_top,
        };
    }

    void set_2d_overlay_state(bool blend) noexcept {
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_CULL_FACE);
        if (blend) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        } else {
            glDisable(GL_BLEND);
        }
    }
} // namespace nao::render::gl