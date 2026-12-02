#pragma once

#include <GLES2/gl2.h>
#include <string>

namespace nao::render {
    class BackgroundRenderer final {
    public:
        explicit BackgroundRenderer(const std::string& png_path);
        ~BackgroundRenderer();

        BackgroundRenderer(const BackgroundRenderer&) = delete;
        BackgroundRenderer& operator=(const BackgroundRenderer&) = delete;
        BackgroundRenderer(BackgroundRenderer&&) = delete;
        BackgroundRenderer& operator=(BackgroundRenderer&&) = delete;

        void draw() const;

    private:
        void init_shaders();
        void load_texture(const std::string& png_path);
        void init_quad();
        void cleanup() noexcept;

        GLuint program_ = 0;
        GLuint texture_ = 0;
        GLuint vbo_ = 0;
        GLint pos_loc_ = -1;
        GLint uv_loc_ = -1;
        GLint tex_loc_ = -1;
    };
} // namespace nao::render