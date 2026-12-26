#pragma once

#include "compositor/views/settings_window_shader.hpp"
#include "model/shell_layout.hpp"
#include "render/font_atlas.hpp"
#include "shell/bottom_bar/icon_scanner.hpp"

#include <GLES2/gl2.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace nao::shell {

class IconPickerWidget final {
public:
    using SelectCallback = std::function<void(const std::string& app_id, const std::string& chosen_path)>;

    IconPickerWidget() = default;
    ~IconPickerWidget();

    IconPickerWidget(const IconPickerWidget&) = delete;
    IconPickerWidget& operator=(const IconPickerWidget&) = delete;

    bool is_open() const noexcept { return open_; }
    const std::string& app_id() const noexcept { return app_id_; }
    const nao::model::Rect& bounds() const noexcept { return bounds_; }

    bool contains(double px, double py) const noexcept {
        return open_ && bounds_.contains(px, py);
    }

    void open(
        std::string app_id,
        const std::string& exec_cmd,
        const std::string& current_icon,
        nao::model::Rect anchor,
        nao::model::Rect window_bounds,
        int title_bar_h,
        SelectCallback on_select
    );

    void close() noexcept;

    bool handle_pointer_move(double px, double py) noexcept;
    bool handle_pointer_press(double px, double py);
    bool handle_pointer_wheel(double delta_y) noexcept;

    bool handle_char(uint32_t codepoint);
    bool handle_backspace();
    bool handle_delete();
    bool handle_move_cursor(int delta) noexcept;
    bool handle_submit();

    void draw(
        int screen_w,
        int screen_h,
        const SettingsWindowShader& shader,
        const nao::render::FontAtlas* font_atlas,
        const RgbaColor& accent_color,
        const RgbaColor& border_color,
        const RgbaColor& row_bg,
        const RgbaColor& row_hover_bg,
        const RgbaColor& nav_active_bg,
        const RgbaColor& text_color,
        const RgbaColor& value_color
    ) const;

private:
    enum class FocusField {
        None,
        Filter,
        Path,
    };

    struct Layout {
        int cols = 1;
        int tile_size = 64;
        int gap = 8;
        int visible_rows = 1;
        int total_rows = 0;
        int max_scroll_rows = 0;
        nao::model::Rect filter_rect{};
        nao::model::Rect clear_rect{};
        nao::model::Rect grid_rect{};
        nao::model::Rect path_rect{};
        nao::model::Rect apply_rect{};
    };

    struct GlTextureEntry {
        GLuint id = 0;
        bool failed = false;
    };

    Layout compute_layout() const noexcept;
    void rebuild_filtered_indices();
    int hit_test_tile(double px, double py, const Layout& layout) const noexcept;
    void commit_selection(const std::string& chosen_path);
    void clear_textures() noexcept;
    GLuint get_or_load_png_texture(const std::string& path) const;
    void draw_textured_quad(int screen_w, int screen_h, nao::model::Rect r, GLuint tex_id) const;
    void ensure_quad_shader() const;

    static std::string extract_filter_stem(const std::string& exec_cmd);

    bool open_ = false;
    std::string app_id_;
    nao::model::Rect bounds_{};

    std::vector<IconCandidate> all_candidates_;
    std::vector<std::size_t> filtered_indices_;

    int scroll_rows_ = 0;
    int hover_tile_ = -1;
    bool apply_hovered_ = false;
    bool clear_hovered_ = false;

    FocusField focus_ = FocusField::None;
    std::string filter_query_;
    std::size_t filter_cursor_ = 0;

    std::string custom_path_;
    std::size_t path_cursor_ = 0;

    SelectCallback on_select_;

    mutable std::unordered_map<std::string, GlTextureEntry> tex_cache_;
    mutable GLuint quad_program_ = 0;
    mutable GLint quad_pos_loc_ = -1;
    mutable GLint quad_uv_loc_ = -1;
    mutable GLint quad_tex_loc_ = -1;
    mutable bool quad_shader_tried_ = false;
};

} // namespace nao::shell