#pragma once

#include "model/shell_layout.hpp"
#include "platform/battery_info.hpp"
#include "render/font_atlas.hpp"
#include "shared/transparency.hpp"

#include <GLES2/gl2.h>
#include <memory>
#include <string>
#include <vector>

namespace nao::shell {
    struct TopBarConfig {
        int transparency = 12;
    };

    struct TopBarTrayItem {
        std::string id;
        std::string label;
        int width = 0; // 0 = auto-measure from label
        float r = 0.16f;
        float g = 0.34f;
        float b = 0.56f;
        bool visible = true;
    };

    class TopBar final : public ITransparencyConfigurable {
    public:
        TopBar(int screen_w, int screen_h);
        TopBar(int screen_w, int screen_h, const TopBarConfig& config);
        ~TopBar();

        TopBar(const TopBar&) = delete;
        TopBar& operator=(const TopBar&) = delete;
        TopBar(TopBar&&) = delete;
        TopBar& operator=(TopBar&&) = delete;

        void set_screen_size(int screen_w, int screen_h) noexcept;
        void set_config(const TopBarConfig& config) noexcept;
        [[nodiscard]] const TopBarConfig& config() const noexcept { return config_; }

        void set_tray_items(std::vector<TopBarTrayItem> items);
        void upsert_tray_item(const TopBarTrayItem& item);
        void remove_tray_item(const std::string& id);
        [[nodiscard]] const std::vector<TopBarTrayItem>& tray_items() const noexcept { return tray_items_; }

        void set_transparency(int transparency_percent) noexcept override;
        [[nodiscard]] int transparency() const noexcept override { return config_.transparency; }

        void draw(
            const nao::model::Rect& top_bar,
            const std::string& clock_text,
            const nao::platform::BatteryInfo& battery
        ) const;

    private:
        void init_shaders();
        void init_quad();
        void draw_rect(int x, int y, int w, int h, float r, float g, float b, float a) const;
        void draw_text(
            int x,
            int y,
            const std::string& text,
            const RgbaColor& color
        ) const;
        void draw_battery_widget(
            int x,
            int pill_y,
            int pill_h,
            int font_y,
            float alpha_scale,
            const nao::platform::BatteryInfo& battery
        ) const;
        void cleanup() noexcept;

        int screen_w_ = 0;
        int screen_h_ = 0;
        TopBarConfig config_;
        std::vector<TopBarTrayItem> tray_items_;

        GLuint rect_program_ = 0;
        GLint rect_pos_loc_ = -1;
        GLint rect_color_loc_ = -1;
        GLuint vbo_ = 0;

        std::unique_ptr<nao::render::FontAtlas> font_atlas_;
    };
} // namespace nao::shell