#pragma once

#include "shell/bottom_bar/bottom_bar_config_loader.hpp"
#include <GLES2/gl2.h>

namespace nao::shell {
    class SettingsWindowShader {
    public:
        SettingsWindowShader();
        ~SettingsWindowShader();

        SettingsWindowShader(const SettingsWindowShader&) = delete;
        SettingsWindowShader& operator=(const SettingsWindowShader&) = delete;
        SettingsWindowShader(SettingsWindowShader&&) = delete;
        SettingsWindowShader& operator=(SettingsWindowShader&&) = delete;

        bool valid() const noexcept { return program_ != 0; }

        void draw_rect(
            int screen_w,
            int screen_h,
            int x,
            int y,
            int w,
            int h,
            const RgbaColor& color
        ) const;

    private:
        GLuint program_ = 0;
        GLint color_loc_ = -1;
    };
} // namespace nao::shell