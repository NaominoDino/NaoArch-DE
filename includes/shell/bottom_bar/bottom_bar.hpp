#pragma once

#include "model/shell_layout.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"

#include <GLES2/gl2.h>
#include <string>
#include <vector>

namespace nao::shell {
    class BottomBar final {
    public:
        BottomBar(
            int screen_w,
            int screen_h,
            const std::vector<nao::model::AppConfigItem>& apps,
            const BottomBarConfig& config = {}
        );
        ~BottomBar();

        BottomBar(const BottomBar&) = delete;
        BottomBar& operator=(const BottomBar&) = delete;
        BottomBar(BottomBar&&) = delete;
        BottomBar& operator=(BottomBar&&) = delete;

        void set_screen_size(int screen_w, int screen_h) noexcept;
        void set_config(const BottomBarConfig& config);
        const BottomBarConfig& config() const noexcept { return config_; }

        void set_hovered_slot(std::string slot_id);
        const std::string& hovered_slot() const noexcept { return hovered_slot_id_; }

        void draw(
            const nao::model::Rect& bottom_bar,
            const std::vector<nao::model::AppSlot>& app_slots
        ) const;

    private:
        void init_shaders();
        void init_quad();
        void load_icons(const std::vector<nao::model::AppConfigItem>& apps);
        void draw_rect(int x, int y, int w, int h, float r, float g, float b, float a) const;
        void draw_circle_fill(float cx, float cy, float radius, const RgbaColor& color) const;
        void draw_circle_ring(float cx, float cy, float radius, float thickness, const RgbaColor& color, float start_angle = 0.0f,float sweep_angle = 6.28318530718f) const;
        void draw_hover_corners(const nao::model::Rect& rect, int pad) const;
        void draw_icon(int x, int y, int w, int h, GLuint texture) const;
        void cleanup() noexcept;

        int screen_w_ = 0;
        int screen_h_ = 0;
        BottomBarConfig config_;
        std::string hovered_slot_id_;

        GLuint rect_program_ = 0;
        GLint rect_pos_loc_ = -1;
        GLint rect_color_loc_ = -1;

        GLuint tex_program_ = 0;
        GLint tex_pos_loc_ = -1;
        GLint tex_uv_loc_ = -1;
        GLint tex_sampler_loc_ = -1;

        GLuint vbo_ = 0;
        std::vector<GLuint> icon_textures_;
    };
} // namespace nao::shell