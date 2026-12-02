#include "shell/top_bar.hpp"
#include "shell/top_bar_glyphs.hpp"
#include "shell/top_bar_shaders.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace nao::shell {
    namespace {

    GLuint compile_shader(GLenum type, const char* src) {
        GLuint shader = glCreateShader(type);
        if (shader == 0) {
            throw std::runtime_error("TopBar: glCreateShader failed");
        }
        glShaderSource(shader, 1, &src, nullptr);
        glCompileShader(shader);

        GLint compiled = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
        if (!compiled) {
            char log[512]{};
            glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
            glDeleteShader(shader);
            throw std::runtime_error(std::string("TopBar: shader compile error: ") + log);
        }
        return shader;
    }

    GLuint link_program(const char* vs_src, const char* fs_src) {
        GLuint vs = compile_shader(GL_VERTEX_SHADER, vs_src);
        GLuint fs = 0;
        try {
            fs = compile_shader(GL_FRAGMENT_SHADER, fs_src);
        } catch (...) {
            glDeleteShader(vs);
            throw;
        }

        GLuint prog = glCreateProgram();
        if (prog == 0) {
            glDeleteShader(fs);
            glDeleteShader(vs);
            throw std::runtime_error("TopBar: glCreateProgram failed");
        }

        glAttachShader(prog, vs);
        glAttachShader(prog, fs);
        glLinkProgram(prog);

        glDeleteShader(vs);
        glDeleteShader(fs);

        GLint linked = 0;
        glGetProgramiv(prog, GL_LINK_STATUS, &linked);
        if (!linked) {
            char log[512]{};
            glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
            glDeleteProgram(prog);
            throw std::runtime_error(std::string("TopBar: program link error: ") + log);
        }
        return prog;
    }

    std::array<float, 4> make_ndc_rect(int x, int y, int w, int h, int screen_w, int screen_h) noexcept {
        const float x0 = (static_cast<float>(x) / static_cast<float>(screen_w)) * 2.0f - 1.0f;
        const float x1 = (static_cast<float>(x + w) / static_cast<float>(screen_w)) * 2.0f - 1.0f;
        const float y_top = 1.0f - (static_cast<float>(y) / static_cast<float>(screen_h)) * 2.0f;
        const float y_bot = 1.0f - (static_cast<float>(y + h) / static_cast<float>(screen_h)) * 2.0f;
        return {x0, y_top, x1, y_bot};
    }

    } // namespace

    TopBar::TopBar(int screen_w, int screen_h)
        : screen_w_(screen_w), screen_h_(screen_h) {
        try {
            init_shaders();
            init_quad();
            init_font_atlas();
        } catch (...) {
            cleanup();
            throw;
        }
    }

    TopBar::~TopBar() {
        cleanup();
    }

    void TopBar::set_screen_size(int screen_w, int screen_h) noexcept {
        screen_w_ = screen_w;
        screen_h_ = screen_h;
    }

    void TopBar::init_shaders() {
        rect_program_ = link_program(
            shaders::kTopBarRectVertexShader,
            shaders::kTopBarRectFragmentShader
        );
        rect_pos_loc_ = glGetAttribLocation(rect_program_, "a_pos");
        rect_color_loc_ = glGetUniformLocation(rect_program_, "u_color");

        text_program_ = link_program(
            shaders::kTopBarTextVertexShader,
            shaders::kTopBarTextFragmentShader
        );
        text_pos_loc_ = glGetAttribLocation(text_program_, "a_pos");
        text_uv_loc_ = glGetAttribLocation(text_program_, "a_uv");
        text_sampler_loc_ = glGetUniformLocation(text_program_, "u_tex");
        text_color_loc_ = glGetUniformLocation(text_program_, "u_color");
    }

    void TopBar::init_quad() {
        const float empty[24]{};
        glGenBuffers(1, &vbo_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferData(GL_ARRAY_BUFFER, sizeof(empty), empty, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    void TopBar::init_font_atlas() {
        const int atlas_w = glyphs::kGlyphCount * glyphs::kGlyphW;
        const int atlas_h = glyphs::kGlyphH;
        std::vector<uint8_t> rgba(static_cast<size_t>(atlas_w * atlas_h * 4), 0);

        for (int g = 0; g < glyphs::kGlyphCount; ++g) {
            const char ch = static_cast<char>(glyphs::kFirstAscii + g);
            const auto& rows = glyphs::glyph_rows(ch);
            for (int row = 0; row < glyphs::kGlyphH; ++row) {
                for (int col = 0; col < glyphs::kGlyphW; ++col) {
                    const bool on = ((rows[static_cast<size_t>(row)] >> (glyphs::kGlyphW - 1 - col)) & 0x1U) != 0;
                    const int px = g * glyphs::kGlyphW + col;
                    const int py = row;
                    const size_t idx = static_cast<size_t>((py * atlas_w + px) * 4);
                    rgba[idx + 0] = 255;
                    rgba[idx + 1] = 255;
                    rgba[idx + 2] = 255;
                    rgba[idx + 3] = on ? 255 : 0;
                }
            }
        }

        glGenTextures(1, &font_tex_);
        glBindTexture(GL_TEXTURE_2D, font_tex_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_RGBA,
            atlas_w,
            atlas_h,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            rgba.data()
        );
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    void TopBar::draw_rect(int x, int y, int w, int h, float r, float g, float b, float a) const {
        if (rect_program_ == 0 || vbo_ == 0 || screen_w_ <= 0 || screen_h_ <= 0 || w <= 0 || h <= 0) {
            return;
        }

        const auto [x0, y_top, x1, y_bot] = make_ndc_rect(x, y, w, h, screen_w_, screen_h_);

        const float quad[] = {
            x0, y_top,
            x0, y_bot,
            x1, y_bot,

            x0, y_top,
            x1, y_bot,
            x1, y_top,
        };

        glUseProgram(rect_program_);
        if (rect_color_loc_ >= 0) {
            glUniform4f(rect_color_loc_, r, g, b, a);
        }

        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(quad), quad);

        if (rect_pos_loc_ >= 0) {
            glEnableVertexAttribArray(static_cast<GLuint>(rect_pos_loc_));
            glVertexAttribPointer(
                static_cast<GLuint>(rect_pos_loc_),
                2,
                GL_FLOAT,
                GL_FALSE,
                static_cast<GLsizei>(2 * sizeof(float)),
                reinterpret_cast<const void*>(0)
            );
        }

        glDrawArrays(GL_TRIANGLES, 0, 6);

        if (rect_pos_loc_ >= 0) {
            glDisableVertexAttribArray(static_cast<GLuint>(rect_pos_loc_));
        }
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    void TopBar::draw_text(
        int x,
        int y,
        int pixel_height,
        const std::string& text,
        float r,
        float g,
        float b,
        float a
    ) const {
        if (text_program_ == 0 || vbo_ == 0 || font_tex_ == 0 || text.empty() ||
            screen_w_ <= 0 || screen_h_ <= 0 || pixel_height <= 0) {
            return;
        }

        const float scale = static_cast<float>(pixel_height) / static_cast<float>(glyphs::kGlyphH);
        const float glyph_px_w = static_cast<float>(glyphs::kGlyphW) * scale;
        const float advance_px = (static_cast<float>(glyphs::kGlyphW) + 1.0f) * scale;
        const int atlas_w = glyphs::kGlyphCount * glyphs::kGlyphW;

        glUseProgram(text_program_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, font_tex_);
        if (text_sampler_loc_ >= 0) {
            glUniform1i(text_sampler_loc_, 0);
        }
        if (text_color_loc_ >= 0) {
            glUniform4f(text_color_loc_, r, g, b, a);
        }

        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        constexpr GLsizei stride = static_cast<GLsizei>(4 * sizeof(float));

        if (text_pos_loc_ >= 0) {
            glEnableVertexAttribArray(static_cast<GLuint>(text_pos_loc_));
            glVertexAttribPointer(
                static_cast<GLuint>(text_pos_loc_),
                2,
                GL_FLOAT,
                GL_FALSE,
                stride,
                reinterpret_cast<const void*>(0)
            );
        }
        if (text_uv_loc_ >= 0) {
            glEnableVertexAttribArray(static_cast<GLuint>(text_uv_loc_));
            glVertexAttribPointer(
                static_cast<GLuint>(text_uv_loc_),
                2,
                GL_FLOAT,
                GL_FALSE,
                stride,
                reinterpret_cast<const void*>(2 * sizeof(float))
            );
        }

        for (size_t i = 0; i < text.size(); ++i) {
            const unsigned char uch = static_cast<unsigned char>(text[i]);
            const int clamped_ascii = (uch >= glyphs::kFirstAscii && uch <= glyphs::kLastAscii)
                ? static_cast<int>(uch)
                : static_cast<int>(' ');
            const int glyph_index = clamped_ascii - glyphs::kFirstAscii;

            const int gx = x + static_cast<int>(static_cast<float>(i) * advance_px);
            const int gw = std::max(1, static_cast<int>(glyph_px_w));
            const auto [x0, y_top, x1, y_bot] = make_ndc_rect(gx, y, gw, pixel_height, screen_w_, screen_h_);

            const float u0 = static_cast<float>(glyph_index * glyphs::kGlyphW) / static_cast<float>(atlas_w);
            const float u1 = static_cast<float>((glyph_index + 1) * glyphs::kGlyphW) / static_cast<float>(atlas_w);
            const float v0 = 0.0f;
            const float v1 = 1.0f;

            const float verts[] = {
                x0, y_top, u0, v0,
                x0, y_bot, u0, v1,
                x1, y_bot, u1, v1,

                x0, y_top, u0, v0,
                x1, y_bot, u1, v1,
                x1, y_top, u1, v0,
            };

            glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }

        if (text_pos_loc_ >= 0) {
            glDisableVertexAttribArray(static_cast<GLuint>(text_pos_loc_));
        }
        if (text_uv_loc_ >= 0) {
            glDisableVertexAttribArray(static_cast<GLuint>(text_uv_loc_));
        }
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    void TopBar::draw(
        const nao::model::Rect& top_bar,
        const std::string& clock_text,
        const nao::platform::BatteryInfo& battery
    ) const {
        if (rect_program_ == 0 || vbo_ == 0 || top_bar.w <= 0 || top_bar.h <= 0) {
            return;
        }

        glDisable(GL_DEPTH_TEST);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        draw_rect(top_bar.x, top_bar.y, top_bar.w, top_bar.h, 0.07f, 0.09f, 0.13f, 0.88f);

        const int pad_y = top_bar.h > 10 ? 5 : 1;
        const int pill_h = std::max(4, top_bar.h - pad_y * 2);
        const int pill_y = top_bar.y + pad_y;
        const int font_h = std::max(7, std::min(14, pill_h - 6));
        const int font_y = pill_y + (pill_h - font_h) / 2;

        if (!clock_text.empty()) {
            const int clock_w = static_cast<int>(clock_text.size()) * (font_h + 2) + 16;
            draw_rect(top_bar.x + 12, pill_y, clock_w, pill_h, 0.18f, 0.24f, 0.34f, 0.92f);
            draw_text(top_bar.x + 20, font_y, font_h, clock_text, 0.96f, 0.97f, 0.99f, 1.0f);
        }

        const int bat_w = 136;
        const int bat_x = top_bar.x + top_bar.w - bat_w - 12;
        draw_rect(bat_x, pill_y, bat_w, pill_h, 0.15f, 0.18f, 0.24f, 0.92f);

        if (battery.available) {
            const int clamped = std::clamp(battery.capacity, 0, 100);
            const int fill_w = (bat_w * clamped) / 100;
            float r = 0.20f, g = 0.72f, b = 0.38f;
            if (battery.is_charging()) {
                r = 0.22f; g = 0.62f; b = 0.92f;
            } else if (clamped <= 20) {
                r = 0.85f; g = 0.24f; b = 0.24f;
            } else if (clamped <= 45) {
                r = 0.88f; g = 0.65f; b = 0.18f;
            }
            if (fill_w > 0) {
                draw_rect(bat_x, pill_y, fill_w, pill_h, r, g, b, 0.95f);
            }

            const std::string bat_label = std::to_string(clamped) + "%";
            draw_text(bat_x + 8, font_y, font_h, bat_label, 1.0f, 1.0f, 1.0f, 1.0f);
        } else {
            draw_text(bat_x + 8, font_y, font_h, "NO BAT", 0.75f, 0.78f, 0.82f, 1.0f);
        }

        glUseProgram(0);
        glDisable(GL_BLEND);
    }

    void TopBar::cleanup() noexcept {
        if (font_tex_ != 0) {
            glDeleteTextures(1, &font_tex_);
            font_tex_ = 0;
        }
        if (vbo_ != 0) {
            glDeleteBuffers(1, &vbo_);
            vbo_ = 0;
        }
        if (text_program_ != 0) {
            glDeleteProgram(text_program_);
            text_program_ = 0;
        }
        if (rect_program_ != 0) {
            glDeleteProgram(rect_program_);
            rect_program_ = 0;
        }
    }
} // namespace nao::shell