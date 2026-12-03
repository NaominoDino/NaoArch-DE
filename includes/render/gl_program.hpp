#pragma once

#include <GLES2/gl2.h>
#include <array>
#include <initializer_list>
#include <string>
#include <utility>

namespace nao::render::gl {
    using AttribBinding = std::pair<GLuint, const char*>;

    // Non-throwing helpers (return 0 on failure and log to std::cerr)
    GLuint try_compile_shader(GLenum type, const char* src, const char* tag = "GL") noexcept;
    GLuint try_link_program(
        const char* vs_src,
        const char* fs_src,
        std::initializer_list<AttribBinding> attribs = {},
        const char* tag = "GL"
    );

    // Throwing helpers (throw std::runtime_error on failure)
    GLuint compile_shader(GLenum type, const char* src, const char* tag = "GL");
    GLuint link_program(
        const char* vs_src,
        const char* fs_src,
        std::initializer_list<AttribBinding> attribs = {},
        const char* tag = "GL"
    );

    // Screen pixel space (top-left origin) -> OpenGL NDC (-1..1)
    inline float to_ndc_x(float px, int screen_w) noexcept {
        return (px / static_cast<float>(screen_w)) * 2.0f - 1.0f;
    }

    inline float to_ndc_y(float py, int screen_h) noexcept {
        return 1.0f - (py / static_cast<float>(screen_h)) * 2.0f;
    }

    // Two triangles (6 vec2 vertices = 12 floats) in NDC for a screen rectangle
    std::array<float, 12> build_screen_quad(
        int screen_w,
        int screen_h,
        float x,
        float y,
        float w,
        float h
    ) noexcept;

    void set_2d_overlay_state(bool blend) noexcept;
} // namespace nao::render::gl