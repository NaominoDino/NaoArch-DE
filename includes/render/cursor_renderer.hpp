#pragma once

#include <GLES2/gl2.h>

namespace nao::render {
    class CursorRenderer final {
    public:
        CursorRenderer(int screen_w, int screen_h);
        ~CursorRenderer();

        CursorRenderer(const CursorRenderer&) = delete;
        CursorRenderer& operator=(const CursorRenderer&) = delete;
        CursorRenderer(CursorRenderer&&) = delete;
        CursorRenderer& operator=(CursorRenderer&&) = delete;

        void set_screen_size(int screen_w, int screen_h) noexcept;
        void set_visible(bool visible) noexcept;
        bool visible() const noexcept { return visible_; }

        void draw(double x, double y) const;

    private:
        void init_gl();
        void cleanup() noexcept;

        int screen_w_ = 0;
        int screen_h_ = 0;
        bool visible_ = true;

        GLuint program_ = 0;
        GLuint vbo_ = 0;
        GLint pos_loc_ = -1;
        GLint color_loc_ = -1;
    };
} // namespace nao::render