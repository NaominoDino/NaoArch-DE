#pragma once

#include "shell/bottom_bar/bottom_bar_config_loader.hpp"

#include <GLES2/gl2.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#include <cstdint>
#include <string>
#include <unordered_map>

namespace nao::render {
    struct GlyphMetrics {
        float u0 = 0.0f;
        float v0 = 0.0f;
        float u1 = 0.0f;
        float v1 = 0.0f;
        int width = 0;
        int height = 0;
        int bearing_x = 0;
        int bearing_y = 0;
        int advance_px = 0;
    };

    class FontAtlas {
    public:
        FontAtlas(const std::string& font_path, int pixel_height);
        ~FontAtlas();

        FontAtlas(const FontAtlas&) = delete;
        FontAtlas& operator=(const FontAtlas&) = delete;
        FontAtlas(FontAtlas&&) = delete;
        FontAtlas& operator=(FontAtlas&&) = delete;

        bool valid() const noexcept { return valid_; }
        int pixel_height() const noexcept { return pixel_height_; }

        float measure_text_width(const std::string& text) const noexcept;

        void draw_text(
            int screen_w,
            int screen_h,
            const std::string& text,
            float x,
            float y,
            const nao::shell::RgbaColor& color,
            bool clip_vertically = false,
            float clip_top = 0.0f,
            float clip_bottom = 0.0f
        ) const;

    private:
        bool init_freetype(const std::string& font_path);
        bool init_gl_program();
        void cleanup() noexcept;

        int pixel_height_ = 16;
        bool valid_ = false;

        FT_Library ft_lib_ = nullptr;
        FT_Face ft_face_ = nullptr;

        GLuint atlas_tex_ = 0;
        int atlas_w_ = 512;
        int atlas_h_ = 512;

        GLuint program_ = 0;
        GLint tex_loc_ = -1;
        GLint color_loc_ = -1;

        std::unordered_map<char32_t, GlyphMetrics> glyphs_;
    };
} // namespace nao::render