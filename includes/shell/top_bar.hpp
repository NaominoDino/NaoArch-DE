#pragma once

#include "model/shell_layout.hpp"
#include "platform/battery_info.hpp"

#include <GLES2/gl2.h>
#include <string>

namespace nao::shell {
    class TopBar final {
    public:
        TopBar(int screen_w, int screen_h);
        ~TopBar();

        TopBar(const TopBar&) = delete;
        TopBar& operator=(const TopBar&) = delete;
        TopBar(TopBar&&) = delete;
        TopBar& operator=(TopBar&&) = delete;

        void set_screen_size(int screen_w, int screen_h) noexcept;
        void draw(
            const nao::model::Rect& top_bar,
            const std::string& clock_text,
            const nao::platform::BatteryInfo& battery
        ) const;

    private:
        void init_shaders();
        void init_quad();
        void init_font_atlas();
        void draw_rect(int x, int y, int w, int h, float r, float g, float b, float a) const;
        void draw_text(int x, int y, int pixel_height, const std::string& text, float r, float g, float b, float a) const;
        void cleanup() noexcept;

        int screen_w_ = 0;
        int screen_h_ = 0;

        GLuint rect_program_ = 0;
        GLint rect_pos_loc_ = -1;
        GLint rect_color_loc_ = -1;

        GLuint text_program_ = 0;
        GLint text_pos_loc_ = -1;
        GLint text_uv_loc_ = -1;
        GLint text_sampler_loc_ = -1;
        GLint text_color_loc_ = -1;

        GLuint vbo_ = 0;
        GLuint font_tex_ = 0;
    };
} // namespace nao::shell