#include "render/font_atlas.hpp"

#include <algorithm>
#include <cstring>
#include <iostream>
#include <vector>

namespace nao::render {
    namespace {
    constexpr const char* kTextVertexShader = R"(
        attribute vec2 a_pos;
        attribute vec2 a_uv;
        varying vec2 v_uv;
        void main() {
            v_uv = a_uv;
            gl_Position = vec4(a_pos, 0.0, 1.0);
        }
    )";

    constexpr const char* kTextFragmentShader = R"(
        precision mediump float;
        varying vec2 v_uv;
        uniform sampler2D u_tex;
        uniform vec4 u_color;
        void main() {
            float alpha = texture2D(u_tex, v_uv).a;
            gl_FragColor = vec4(u_color.rgb, u_color.a * alpha);
        }
    )";

    GLuint compile_shader(GLenum type, const char* src) {
        const GLuint s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);

        GLint ok = GL_FALSE;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[512]{};
            glGetShaderInfoLog(s, sizeof(log), nullptr, log);
            std::cerr << "FontAtlas shader error: " << log << "\n";
            glDeleteShader(s);
            return 0;
        }
        return s;
    }

    bool next_utf8_codepoint(const std::string& text, size_t& i, char32_t& out) noexcept {
        if (i >= text.size()) {
            return false;
        }

        const unsigned char b0 = static_cast<unsigned char>(text[i]);
        if (b0 < 0x80) {
            out = static_cast<char32_t>(b0);
            i += 1;
            return true;
        }

        if ((b0 & 0xE0) == 0xC0 && i + 1 < text.size()) {
            const unsigned char b1 = static_cast<unsigned char>(text[i + 1]);
            out = (static_cast<char32_t>(b0 & 0x1F) << 6) |
                  static_cast<char32_t>(b1 & 0x3F);
            i += 2;
            return true;
        }

        if ((b0 & 0xF0) == 0xE0 && i + 2 < text.size()) {
            const unsigned char b1 = static_cast<unsigned char>(text[i + 1]);
            const unsigned char b2 = static_cast<unsigned char>(text[i + 2]);
            out = (static_cast<char32_t>(b0 & 0x0F) << 12) |
                  (static_cast<char32_t>(b1 & 0x3F) << 6) |
                  static_cast<char32_t>(b2 & 0x3F);
            i += 3;
            return true;
        }

        if ((b0 & 0xF8) == 0xF0 && i + 3 < text.size()) {
            const unsigned char b1 = static_cast<unsigned char>(text[i + 1]);
            const unsigned char b2 = static_cast<unsigned char>(text[i + 2]);
            const unsigned char b3 = static_cast<unsigned char>(text[i + 3]);
            out = (static_cast<char32_t>(b0 & 0x07) << 18) |
                  (static_cast<char32_t>(b1 & 0x3F) << 12) |
                  (static_cast<char32_t>(b2 & 0x3F) << 6) |
                  static_cast<char32_t>(b3 & 0x3F);
            i += 4;
            return true;
        }

        out = static_cast<char32_t>(b0);
        i += 1;
        return true;
    }

    } // namespace

    FontAtlas::FontAtlas(const std::string& font_path, int pixel_height)
        : pixel_height_(std::max(8, pixel_height)) {
        if (init_freetype(font_path) && init_gl_program()) {
            valid_ = true;
        } else {
            cleanup();
        }
    }

    FontAtlas::~FontAtlas() {
        cleanup();
    }

    void FontAtlas::cleanup() noexcept {
        glyphs_.clear();
        if (program_ != 0) {
            glDeleteProgram(program_);
            program_ = 0;
        }
        if (atlas_tex_ != 0) {
            glDeleteTextures(1, &atlas_tex_);
            atlas_tex_ = 0;
        }
        if (ft_face_) {
            FT_Done_Face(ft_face_);
            ft_face_ = nullptr;
        }
        if (ft_lib_) {
            FT_Done_FreeType(ft_lib_);
            ft_lib_ = nullptr;
        }
        valid_ = false;
    }

    bool FontAtlas::init_freetype(const std::string& font_path) {
        if (FT_Init_FreeType(&ft_lib_) != 0) {
            std::cerr << "FontAtlas: FT_Init_FreeType failed\n";
            return false;
        }

        if (FT_New_Face(ft_lib_, font_path.c_str(), 0, &ft_face_) != 0) {
            std::cerr << "FontAtlas: failed to load font '" << font_path << "'\n";
            return false;
        }

        FT_Set_Pixel_Sizes(ft_face_, 0, static_cast<FT_UInt>(pixel_height_));

        std::vector<unsigned char> atlas_pixels(static_cast<size_t>(atlas_w_) * atlas_h_, 0);

        std::vector<char32_t> codepoints;
        codepoints.reserve(100);
        for (char32_t cp = 32; cp <= 126; ++cp) {
            codepoints.push_back(cp);
        }
        codepoints.push_back(U'⌄');

        int pen_x = 1;
        int pen_y = 1;
        int row_h = 0;

        for (char32_t cp : codepoints) {
            if (FT_Load_Char(ft_face_, cp, FT_LOAD_RENDER) != 0) {
                continue;
            }

            const FT_Bitmap& bmp = ft_face_->glyph->bitmap;
            const int gw = static_cast<int>(bmp.width);
            const int gh = static_cast<int>(bmp.rows);

            if (pen_x + gw + 1 >= atlas_w_) {
                pen_x = 1;
                pen_y += row_h + 2;
                row_h = 0;
            }

            if (pen_y + gh + 1 >= atlas_h_) {
                std::cerr << "FontAtlas: atlas full at codepoint U+" << std::hex << static_cast<uint32_t>(cp) << std::dec << "\n";
                break;
            }

            if (bmp.buffer && gw > 0 && gh > 0) {
                const int pitch = std::abs(bmp.pitch);
                for (int row = 0; row < gh; ++row) {
                    const unsigned char* src_row = bmp.buffer + static_cast<size_t>(row) * pitch;
                    unsigned char* dst_row = atlas_pixels.data() +
                        static_cast<size_t>(pen_y + row) * atlas_w_ + pen_x;
                    std::memcpy(dst_row, src_row, static_cast<size_t>(gw));
                }
            }

            GlyphMetrics m;
            m.u0 = static_cast<float>(pen_x) / static_cast<float>(atlas_w_);
            m.v0 = static_cast<float>(pen_y) / static_cast<float>(atlas_h_);
            m.u1 = static_cast<float>(pen_x + gw) / static_cast<float>(atlas_w_);
            m.v1 = static_cast<float>(pen_y + gh) / static_cast<float>(atlas_h_);
            m.width = gw;
            m.height = gh;
            m.bearing_x = ft_face_->glyph->bitmap_left;
            m.bearing_y = ft_face_->glyph->bitmap_top;
            m.advance_px = static_cast<int>(ft_face_->glyph->advance.x >> 6);

            glyphs_[cp] = m;

            pen_x += gw + 2;
            row_h = std::max(row_h, gh);
        }

        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glGenTextures(1, &atlas_tex_);
        glBindTexture(GL_TEXTURE_2D, atlas_tex_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_ALPHA,
            atlas_w_,
            atlas_h_,
            0,
            GL_ALPHA,
            GL_UNSIGNED_BYTE,
            atlas_pixels.data()
        );
        glBindTexture(GL_TEXTURE_2D, 0);

        return true;
    }

    bool FontAtlas::init_gl_program() {
        const GLuint vs = compile_shader(GL_VERTEX_SHADER, kTextVertexShader);
        const GLuint fs = compile_shader(GL_FRAGMENT_SHADER, kTextFragmentShader);
        if (!vs || !fs) {
            if (vs) glDeleteShader(vs);
            if (fs) glDeleteShader(fs);
            return false;
        }

        program_ = glCreateProgram();
        glAttachShader(program_, vs);
        glAttachShader(program_, fs);
        glBindAttribLocation(program_, 0, "a_pos");
        glBindAttribLocation(program_, 1, "a_uv");
        glLinkProgram(program_);

        glDeleteShader(vs);
        glDeleteShader(fs);

        GLint linked = GL_FALSE;
        glGetProgramiv(program_, GL_LINK_STATUS, &linked);
        if (!linked) {
            char log[512]{};
            glGetProgramInfoLog(program_, sizeof(log), nullptr, log);
            std::cerr << "FontAtlas program link error: " << log << "\n";
            glDeleteProgram(program_);
            program_ = 0;
            return false;
        }

        tex_loc_ = glGetUniformLocation(program_, "u_tex");
        color_loc_ = glGetUniformLocation(program_, "u_color");
        return true;
    }

    float FontAtlas::measure_text_width(const std::string& text) const noexcept {
        float total = 0.0f;
        size_t i = 0;
        char32_t cp = 0;
        while (next_utf8_codepoint(text, i, cp)) {
            const auto it = glyphs_.find(cp);
            if (it != glyphs_.end()) {
                total += static_cast<float>(it->second.advance_px);
            }
        }
        return total;
    }

    void FontAtlas::draw_text(
        int screen_w,
        int screen_h,
        const std::string& text,
        float x,
        float y,
        const nao::shell::RgbaColor& color
    ) const {
        if (!valid_ || text.empty() || screen_w <= 0 || screen_h <= 0) {
            return;
        }

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(program_);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, atlas_tex_);
        if (tex_loc_ >= 0) {
            glUniform1i(tex_loc_, 0);
        }
        if (color_loc_ >= 0) {
            glUniform4f(color_loc_, color.r, color.g, color.b, color.a);
        }

        const float baseline_y = y + static_cast<float>(pixel_height_) * 0.8f;
        float cursor_x = x;

        struct Vertex {
            float px, py, u, v;
        };
        std::vector<Vertex> verts;
        verts.reserve(text.size() * 6);

        size_t i = 0;
        char32_t cp = 0;
        while (next_utf8_codepoint(text, i, cp)) {
            const auto it = glyphs_.find(cp);
            if (it == glyphs_.end()) {
                continue;
            }
            const GlyphMetrics& g = it->second;

            const float gx0 = cursor_x + static_cast<float>(g.bearing_x);
            const float gy0 = baseline_y - static_cast<float>(g.bearing_y);
            const float gx1 = gx0 + static_cast<float>(g.width);
            const float gy1 = gy0 + static_cast<float>(g.height);

            const float x0 = (gx0 / static_cast<float>(screen_w)) * 2.0f - 1.0f;
            const float x1 = (gx1 / static_cast<float>(screen_w)) * 2.0f - 1.0f;
            const float y_top = 1.0f - (gy0 / static_cast<float>(screen_h)) * 2.0f;
            const float y_bot = 1.0f - (gy1 / static_cast<float>(screen_h)) * 2.0f;

            verts.push_back({x0, y_top, g.u0, g.v0});
            verts.push_back({x0, y_bot, g.u0, g.v1});
            verts.push_back({x1, y_bot, g.u1, g.v1});

            verts.push_back({x0, y_top, g.u0, g.v0});
            verts.push_back({x1, y_bot, g.u1, g.v1});
            verts.push_back({x1, y_top, g.u1, g.v0});

            cursor_x += static_cast<float>(g.advance_px);
        }

        if (!verts.empty()) {
            GLuint vbo = 0;
            glGenBuffers(1, &vbo);
            glBindBuffer(GL_ARRAY_BUFFER, vbo);
            glBufferData(
                GL_ARRAY_BUFFER,
                static_cast<GLsizeiptr>(verts.size() * sizeof(Vertex)),
                verts.data(),
                GL_STREAM_DRAW
            );

            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<const void*>(0));

            glEnableVertexAttribArray(1);
            glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<const void*>(2 * sizeof(float)));

            glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(verts.size()));

            glDisableVertexAttribArray(0);
            glDisableVertexAttribArray(1);
            glBindBuffer(GL_ARRAY_BUFFER, 0);
            glDeleteBuffers(1, &vbo);
        }

        glBindTexture(GL_TEXTURE_2D, 0);
    }
} // namespace nao::render