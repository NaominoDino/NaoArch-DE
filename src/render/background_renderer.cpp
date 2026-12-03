#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include "render/background_renderer.hpp"
#include "render/background_shaders.hpp"
#include "render/gl_program.hpp"

#include <ios>
#include <iostream>
#include <stdexcept>
#include <string>

namespace nao::render {
    BackgroundRenderer::BackgroundRenderer(const std::string& png_path) {
        try {
            init_shaders();
            load_texture(png_path);
            init_quad();
        } catch (...) {
            cleanup();
            throw;
        }
    }

    BackgroundRenderer::~BackgroundRenderer() {
        cleanup();
    }

    void BackgroundRenderer::init_shaders() {
        program_ = gl::link_program(
            shaders::kBackgroundVertexShader,
            shaders::kBackgroundFragmentShader,
            {},
            "BackgroundRenderer"
        );
        pos_loc_ = glGetAttribLocation(program_, "a_pos");
        uv_loc_ = glGetAttribLocation(program_, "a_uv");
        tex_loc_ = glGetUniformLocation(program_, "u_tex");
    }

    void BackgroundRenderer::load_texture(const std::string& png_path) {
        int w = 0;
        int h = 0;
        int channels = 0;
        stbi_uc* pixels = stbi_load(png_path.c_str(), &w, &h, &channels, STBI_rgb_alpha);
        if (!pixels || w <= 0 || h <= 0) {
            if (pixels) {
                stbi_image_free(pixels);
            }
            throw std::runtime_error("BackgroundRenderer: failed to load PNG '" + png_path + "'");
        }

        glGenTextures(1, &texture_);
        glBindTexture(GL_TEXTURE_2D, texture_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_RGBA,
            w,
            h,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            pixels
        );

        stbi_image_free(pixels);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    void BackgroundRenderer::init_quad() {
        // x, y (NDC)    u, v (top-left origin = (0,0), bottom-right = (1,1))
        const float verts[] = {
            -1.0f,  1.0f,  0.0f, 0.0f,
            -1.0f, -1.0f,  0.0f, 1.0f,
            1.0f, -1.0f,  1.0f, 1.0f,

            -1.0f,  1.0f,  0.0f, 0.0f,
            1.0f, -1.0f,  1.0f, 1.0f,
            1.0f,  1.0f,  1.0f, 0.0f,
        };

        glGenBuffers(1, &vbo_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    void BackgroundRenderer::draw() const {
        if (program_ == 0 || texture_ == 0 || vbo_ == 0) {
            return;
        }

        gl::set_2d_overlay_state(false);
        glUseProgram(program_);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture_);
        if (tex_loc_ >= 0) {
            glUniform1i(tex_loc_, 0);
        }

        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        constexpr GLsizei stride = static_cast<GLsizei>(4 * sizeof(float));

        if (pos_loc_ >= 0) {
            glEnableVertexAttribArray(static_cast<GLuint>(pos_loc_));
            glVertexAttribPointer(
                static_cast<GLuint>(pos_loc_),
                2,
                GL_FLOAT,
                GL_FALSE,
                stride,
                reinterpret_cast<const void*>(0)
            );
        }

        if (uv_loc_ >= 0) {
            glEnableVertexAttribArray(static_cast<GLuint>(uv_loc_));
            glVertexAttribPointer(
                static_cast<GLuint>(uv_loc_),
                2,
                GL_FLOAT,
                GL_FALSE,
                stride,
                reinterpret_cast<const void*>(2 * sizeof(float))
            );
        }

        glDrawArrays(GL_TRIANGLES, 0, 6);

        const GLenum err = glGetError();
        if (err != GL_NO_ERROR) {
            std::cerr << "BackgroundRenderer: glDrawArrays error 0x" << std::hex << err << std::dec << "\n";
        }

        if (pos_loc_ >= 0) {
            glDisableVertexAttribArray(static_cast<GLuint>(pos_loc_));
        }
        if (uv_loc_ >= 0) {
            glDisableVertexAttribArray(static_cast<GLuint>(uv_loc_));
        }

        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
        glUseProgram(0);
    }

    void BackgroundRenderer::cleanup() noexcept {
        if (vbo_ != 0) {
            glDeleteBuffers(1, &vbo_);
            vbo_ = 0;
        }
        if (texture_ != 0) {
            glDeleteTextures(1, &texture_);
            texture_ = 0;
        }
        if (program_ != 0) {
            glDeleteProgram(program_);
            program_ = 0;
        }
    }
} // namespace nao::render