// includes/render/cursor_renderer.hpp
#pragma once

#include <GLES2/gl2.h>
#include <cstddef>

namespace nao::render {
    enum class CursorStyle {
        Arrow,
        ResizeHorizontal,
        ResizeVertical,
        ResizeDiagonalNWSE,
        ResizeDiagonalNESW,
    };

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

        void set_style(CursorStyle style) noexcept { style_ = style; }
        CursorStyle style() const noexcept { return style_; }

        void draw(double x, double y) const;

    private:
        void init_gl();
        void cleanup() noexcept;
        void upload_and_draw(const float* data, std::size_t float_count, GLsizei vertex_count) const;

        int screen_w_ = 0;
        int screen_h_ = 0;
        bool visible_ = true;
        CursorStyle style_ = CursorStyle::Arrow;

        GLuint program_ = 0;
        GLuint vbo_ = 0;
        mutable std::size_t vbo_capacity_bytes_ = 0;
        GLint pos_loc_ = -1;
        GLint color_loc_ = -1;
    };
} // namespace nao::render