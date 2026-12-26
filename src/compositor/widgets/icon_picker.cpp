#include "compositor/widgets/icon_picker.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <png.h>
#include <cstdio>

namespace fs = std::filesystem;

namespace nao::shell {
namespace {

std::string to_lower_copy(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
}

std::string encode_utf8(uint32_t cp) {
    std::string out;
    if (cp <= 0x7Fu) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FFu) {
        out.push_back(static_cast<char>(0xC0u | ((cp >> 6) & 0x1Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp <= 0xFFFFu) {
        out.push_back(static_cast<char>(0xE0u | ((cp >> 12) & 0x0Fu)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp <= 0x10FFFFu) {
        out.push_back(static_cast<char>(0xF0u | ((cp >> 18) & 0x07u)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    }
    return out;
}

std::string short_icon_label(const IconCandidate& candidate) {
    if (!candidate.name.empty()) {
        const std::string stem = fs::path(candidate.name).stem().string();
        return stem.empty() ? candidate.name : stem;
    }
    return fs::path(candidate.path).stem().string();
}

GLuint compile_shader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        glDeleteShader(s);
        return 0;
    }
    return s;
}

GLuint load_rgba_png_texture(const std::string& path) {
    if (to_lower_copy(fs::path(path).extension().string()) != ".png") {
        return 0;
    }

    FILE* fp = std::fopen(path.c_str(), "rb");
    if (!fp) {
        return 0;
    }

    png_byte header[8];
    if (std::fread(header, 1, 8, fp) != 8 || png_sig_cmp(header, 0, 8) != 0) {
        std::fclose(fp);
        return 0;
    }

    png_structp png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
    if (!png_ptr) {
        std::fclose(fp);
        return 0;
    }

    png_infop info_ptr = png_create_info_struct(png_ptr);
    if (!info_ptr) {
        png_destroy_read_struct(&png_ptr, nullptr, nullptr);
        std::fclose(fp);
        return 0;
    }

    if (setjmp(png_jmpbuf(png_ptr))) {
        png_destroy_read_struct(&png_ptr, &info_ptr, nullptr);
        std::fclose(fp);
        return 0;
    }

    png_init_io(png_ptr, fp);
    png_set_sig_bytes(png_ptr, 8);
    png_read_info(png_ptr, info_ptr);

    const png_uint_32 width = png_get_image_width(png_ptr, info_ptr);
    const png_uint_32 height = png_get_image_height(png_ptr, info_ptr);
    const png_byte color_type = png_get_color_type(png_ptr, info_ptr);
    const png_byte bit_depth = png_get_bit_depth(png_ptr, info_ptr);

    if (bit_depth == 16) {
        png_set_strip_16(png_ptr);
    }
    if (color_type == PNG_COLOR_TYPE_PALETTE) {
        png_set_palette_to_rgb(png_ptr);
    }
    if (color_type == PNG_COLOR_TYPE_GRAY && bit_depth < 8) {
        png_set_expand_gray_1_2_4_to_8(png_ptr);
    }
    if (png_get_valid(png_ptr, info_ptr, PNG_INFO_tRNS)) {
        png_set_tRNS_to_alpha(png_ptr);
    }
    if (color_type == PNG_COLOR_TYPE_RGB ||
        color_type == PNG_COLOR_TYPE_GRAY ||
        color_type == PNG_COLOR_TYPE_RGB_ALPHA) {
        png_set_filler(png_ptr, 0xFF, PNG_FILLER_AFTER);
    }
    if (color_type == PNG_COLOR_TYPE_GRAY || color_type == PNG_COLOR_TYPE_GRAY_ALPHA) {
        png_set_gray_to_rgb(png_ptr);
    }

    png_read_update_info(png_ptr, info_ptr);

    const std::size_t rowbytes = png_get_rowbytes(png_ptr, info_ptr);
    std::vector<png_byte> pixels(rowbytes * height);
    std::vector<png_bytep> rows(height);
    for (png_uint_32 y = 0; y < height; ++y) {
        rows[y] = pixels.data() + y * rowbytes;
    }
    png_read_image(png_ptr, rows.data());
    png_destroy_read_struct(&png_ptr, &info_ptr, nullptr);
    std::fclose(fp);

    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA,
        static_cast<GLsizei>(width),
        static_cast<GLsizei>(height),
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        pixels.data()
    );
    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

} // namespace

IconPickerWidget::~IconPickerWidget() {
    clear_textures();
    if (quad_program_ != 0) {
        glDeleteProgram(quad_program_);
        quad_program_ = 0;
    }
}

void IconPickerWidget::clear_textures() noexcept {
    for (auto& kv : tex_cache_) {
        if (kv.second.id != 0) {
            glDeleteTextures(1, &kv.second.id);
            kv.second.id = 0;
        }
    }
    tex_cache_.clear();
}

std::string IconPickerWidget::extract_filter_stem(const std::string& exec_cmd) {
    std::string s = exec_cmd;
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
        s.erase(s.begin());
    }
    const std::string lower = to_lower_copy(s);
    if (lower.rfind("exec ", 0) == 0) {
        s.erase(0, 5);
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
            s.erase(s.begin());
        }
    }
    const std::size_t sp = s.find_first_of(" \t");
    if (sp != std::string::npos) {
        s.erase(sp);
    }
    return to_lower_copy(fs::path(s).stem().string());
}

void IconPickerWidget::rebuild_filtered_indices() {
    filtered_indices_.clear();
    const std::string needle = to_lower_copy(filter_query_);
    for (std::size_t i = 0; i < all_candidates_.size(); ++i) {
        if (needle.empty()) {
            filtered_indices_.push_back(i);
            continue;
        }
        const std::string hay_name = to_lower_copy(all_candidates_[i].name);
        const std::string hay_path = to_lower_copy(all_candidates_[i].path);
        if (hay_name.find(needle) != std::string::npos ||
            hay_path.find(needle) != std::string::npos) {
            filtered_indices_.push_back(i);
        }
    }
    scroll_rows_ = 0;
    hover_tile_ = -1;
}

void IconPickerWidget::open(
    std::string app_id,
    const std::string& exec_cmd,
    const std::string& current_icon,
    nao::model::Rect anchor,
    nao::model::Rect window_bounds,
    int title_bar_h,
    SelectCallback on_select
) {
    app_id_ = std::move(app_id);
    on_select_ = std::move(on_select);
    all_candidates_ = list_icons_for_exec(exec_cmd);

    filter_query_ = extract_filter_stem(exec_cmd);
    filter_cursor_ = filter_query_.size();
    rebuild_filtered_indices();
    // If the app's exec stem has 0 matches, fall back to showing all icons.
    if (filtered_indices_.empty() && !all_candidates_.empty()) {
        filter_query_.clear();
        filter_cursor_ = 0;
        rebuild_filtered_indices();
    }

    scroll_rows_ = 0;
    hover_tile_ = -1;
    apply_hovered_ = false;
    clear_hovered_ = false;
    focus_ = FocusField::None;

    if (!current_icon.empty()) {
        custom_path_ = current_icon;
    } else if (!filtered_indices_.empty()) {
        custom_path_ = all_candidates_[filtered_indices_.front()].path;
    } else if (!all_candidates_.empty()) {
        custom_path_ = all_candidates_.front().path;
    } else {
        custom_path_.clear();
    }
    path_cursor_ = custom_path_.size();

    const int popup_w = std::clamp(window_bounds.w - 40, 340, 500);
    const int popup_h = std::clamp(window_bounds.h - title_bar_h - 32, 300, 430);

    int px = anchor.x;
    int py = anchor.y + anchor.h + 6;
    if (px + popup_w > window_bounds.x + window_bounds.w - 10) {
        px = std::max(window_bounds.x + 10, window_bounds.x + window_bounds.w - popup_w - 10);
    }
    if (py + popup_h > window_bounds.y + window_bounds.h - 10) {
        py = std::max(window_bounds.y + title_bar_h + 10, anchor.y - popup_h - 6);
    }

    bounds_ = nao::model::Rect{px, py, popup_w, popup_h};
    open_ = true;
}

void IconPickerWidget::close() noexcept {
    open_ = false;
    app_id_.clear();
    bounds_ = {};
    scroll_rows_ = 0;
    hover_tile_ = -1;
    apply_hovered_ = false;
    clear_hovered_ = false;
    focus_ = FocusField::None;
    filter_cursor_ = 0;
    path_cursor_ = 0;
    on_select_ = nullptr;
}

IconPickerWidget::Layout IconPickerWidget::compute_layout() const noexcept {
    Layout layout{};
    constexpr int kPad = 10;
    constexpr int kHeaderH = 24;
    constexpr int kFilterH = 30;
    constexpr int kClearW = 64;
    constexpr int kFooterH = 44;
    constexpr int kApplyW = 76;
    constexpr int kGap = 8;
    constexpr int kTileSize = 68;

    layout.gap = kGap;
    layout.tile_size = kTileSize;

    const int inner_w = std::max(kTileSize, bounds_.w - kPad * 2);
    layout.cols = std::max(1, (inner_w + kGap) / (kTileSize + kGap));

    const int filter_y = bounds_.y + kPad + kHeaderH;
    layout.clear_rect = nao::model::Rect{
        bounds_.x + bounds_.w - kPad - kClearW,
        filter_y,
        kClearW,
        kFilterH
    };
    layout.filter_rect = nao::model::Rect{
        bounds_.x + kPad,
        filter_y,
        std::max(80, layout.clear_rect.x - (bounds_.x + kPad) - kGap),
        kFilterH
    };

    const int grid_top = filter_y + kFilterH + kGap;
    const int footer_top = bounds_.y + bounds_.h - kPad - kFooterH;
    const int grid_h = std::max(kTileSize, footer_top - grid_top - kGap);

    layout.grid_rect = nao::model::Rect{bounds_.x + kPad, grid_top, inner_w, grid_h};

    const int stride = kTileSize + kGap;
    layout.visible_rows = std::max(1, (grid_h + kGap) / stride);
    layout.total_rows = static_cast<int>(
        (filtered_indices_.size() + static_cast<std::size_t>(layout.cols) - 1) /
        static_cast<std::size_t>(layout.cols)
    );
    layout.max_scroll_rows = std::max(0, layout.total_rows - layout.visible_rows);

    const int ctrl_h = 32;
    const int ctrl_y = footer_top + (kFooterH - ctrl_h) / 2;
    layout.apply_rect = nao::model::Rect{
        bounds_.x + bounds_.w - kPad - kApplyW,
        ctrl_y,
        kApplyW,
        ctrl_h
    };
    layout.path_rect = nao::model::Rect{
        bounds_.x + kPad,
        ctrl_y,
        std::max(80, layout.apply_rect.x - (bounds_.x + kPad) - kGap),
        ctrl_h
    };
    return layout;
}

int IconPickerWidget::hit_test_tile(double px, double py, const Layout& layout) const noexcept {
    if (!layout.grid_rect.contains(px, py) || filtered_indices_.empty()) {
        return -1;
    }
    const int stride = layout.tile_size + layout.gap;
    const int rel_x = static_cast<int>(px) - layout.grid_rect.x;
    const int rel_y = static_cast<int>(py) - layout.grid_rect.y;
    const int col = rel_x / stride;
    const int row = rel_y / stride;
    if (col < 0 || col >= layout.cols || row < 0) {
        return -1;
    }
    if (rel_x % stride > layout.tile_size || rel_y % stride > layout.tile_size) {
        return -1;
    }
    const std::size_t idx =
        static_cast<std::size_t>(row + scroll_rows_) * static_cast<std::size_t>(layout.cols) +
        static_cast<std::size_t>(col);
    return idx < filtered_indices_.size() ? static_cast<int>(idx) : -1;
}

void IconPickerWidget::commit_selection(const std::string& chosen_path) {
    if (chosen_path.empty()) {
        return;
    }
    auto cb = on_select_;
    const std::string id = app_id_;
    close();
    if (cb) {
        cb(id, chosen_path);
    }
}

bool IconPickerWidget::handle_pointer_move(double px, double py) noexcept {
    if (!open_) {
        return false;
    }
    const Layout layout = compute_layout();
    hover_tile_ = hit_test_tile(px, py, layout);
    apply_hovered_ = layout.apply_rect.contains(px, py);
    clear_hovered_ = layout.clear_rect.contains(px, py);
    return true;
}

bool IconPickerWidget::handle_pointer_press(double px, double py) {
    if (!open_) {
        return false;
    }
    if (!bounds_.contains(px, py)) {
        close();
        return true;
    }

    const Layout layout = compute_layout();
    if (layout.clear_rect.contains(px, py)) {
        filter_query_.clear();
        filter_cursor_ = 0;
        focus_ = FocusField::Filter;
        rebuild_filtered_indices();
        return true;
    }
    if (layout.filter_rect.contains(px, py)) {
        focus_ = FocusField::Filter;
        filter_cursor_ = filter_query_.size();
        return true;
    }
    if (layout.apply_rect.contains(px, py)) {
        commit_selection(custom_path_);
        return true;
    }
    if (layout.path_rect.contains(px, py)) {
        focus_ = FocusField::Path;
        path_cursor_ = custom_path_.size();
        return true;
    }

    const int tile_idx = hit_test_tile(px, py, layout);
    if (tile_idx >= 0 && static_cast<std::size_t>(tile_idx) < filtered_indices_.size()) {
        const std::size_t cand_idx = filtered_indices_[static_cast<std::size_t>(tile_idx)];
        const std::string chosen = all_candidates_[cand_idx].path;
        custom_path_ = chosen;
        path_cursor_ = custom_path_.size();
        commit_selection(chosen);
        return true;
    }

    focus_ = FocusField::None;
    return true;
}

bool IconPickerWidget::handle_pointer_wheel(double delta_y) noexcept {
    if (!open_) {
        return false;
    }
    const Layout layout = compute_layout();
    if (layout.max_scroll_rows > 0 && delta_y != 0.0) {
        const int step = delta_y > 0.0 ? -1 : 1;
        scroll_rows_ = std::clamp(scroll_rows_ + step, 0, layout.max_scroll_rows);
    }
    return true;
}

bool IconPickerWidget::handle_char(uint32_t codepoint) {
    if (!open_ || focus_ == FocusField::None || codepoint < 0x20u || codepoint == 0x7Fu) {
        return false;
    }
    const std::string ch = encode_utf8(codepoint);
    if (focus_ == FocusField::Filter) {
        filter_cursor_ = std::min(filter_cursor_, filter_query_.size());
        filter_query_.insert(filter_cursor_, ch);
        filter_cursor_ += ch.size();
        rebuild_filtered_indices();
        return true;
    }
    path_cursor_ = std::min(path_cursor_, custom_path_.size());
    custom_path_.insert(path_cursor_, ch);
    path_cursor_ += ch.size();
    return true;
}

bool IconPickerWidget::handle_backspace() {
    if (!open_ || focus_ == FocusField::None) {
        return false;
    }
    if (focus_ == FocusField::Filter) {
        if (!filter_query_.empty() && filter_cursor_ > 0) {
            filter_query_.erase(filter_cursor_ - 1, 1);
            --filter_cursor_;
            rebuild_filtered_indices();
        }
        return true;
    }
    if (!custom_path_.empty() && path_cursor_ > 0) {
        custom_path_.erase(path_cursor_ - 1, 1);
        --path_cursor_;
    }
    return true;
}

bool IconPickerWidget::handle_delete() {
    if (!open_ || focus_ == FocusField::None) {
        return false;
    }
    if (focus_ == FocusField::Filter) {
        if (filter_cursor_ < filter_query_.size()) {
            filter_query_.erase(filter_cursor_, 1);
            rebuild_filtered_indices();
        }
        return true;
    }
    if (path_cursor_ < custom_path_.size()) {
        custom_path_.erase(path_cursor_, 1);
    }
    return true;
}

bool IconPickerWidget::handle_move_cursor(int delta) noexcept {
    if (!open_ || focus_ == FocusField::None) {
        return false;
    }
    std::string& target = (focus_ == FocusField::Filter) ? filter_query_ : custom_path_;
    std::size_t& cur = (focus_ == FocusField::Filter) ? filter_cursor_ : path_cursor_;
    if (delta < 0 && cur > 0) {
        --cur;
    } else if (delta > 0 && cur < target.size()) {
        ++cur;
    }
    return true;
}

bool IconPickerWidget::handle_submit() {
    if (!open_ || focus_ == FocusField::None) {
        return false;
    }
    if (focus_ == FocusField::Filter) {
        focus_ = FocusField::None;
        return true;
    }
    commit_selection(custom_path_);
    return true;
}

void IconPickerWidget::ensure_quad_shader() const {
    if (quad_shader_tried_) {
        return;
    }
    quad_shader_tried_ = true;

    static constexpr const char* kVs =
        "attribute vec2 a_pos;\n"
        "attribute vec2 a_uv;\n"
        "varying vec2 v_uv;\n"
        "void main() {\n"
        "    v_uv = a_uv;\n"
        "    gl_Position = vec4(a_pos, 0.0, 1.0);\n"
        "}\n";
    static constexpr const char* kFs =
        "precision mediump float;\n"
        "uniform sampler2D u_tex;\n"
        "varying vec2 v_uv;\n"
        "void main() {\n"
        "    gl_FragColor = texture2D(u_tex, v_uv);\n"
        "}\n";

    GLuint vs = compile_shader(GL_VERTEX_SHADER, kVs);
    GLuint fs_sh = compile_shader(GL_FRAGMENT_SHADER, kFs);
    if (!vs || !fs_sh) {
        if (vs) glDeleteShader(vs);
        if (fs_sh) glDeleteShader(fs_sh);
        return;
    }

    quad_program_ = glCreateProgram();
    glAttachShader(quad_program_, vs);
    glAttachShader(quad_program_, fs_sh);
    glBindAttribLocation(quad_program_, 0, "a_pos");
    glBindAttribLocation(quad_program_, 1, "a_uv");
    glLinkProgram(quad_program_);
    glDeleteShader(vs);
    glDeleteShader(fs_sh);

    GLint linked = 0;
    glGetProgramiv(quad_program_, GL_LINK_STATUS, &linked);
    if (!linked) {
        glDeleteProgram(quad_program_);
        quad_program_ = 0;
        return;
    }
    quad_pos_loc_ = glGetAttribLocation(quad_program_, "a_pos");
    quad_uv_loc_ = glGetAttribLocation(quad_program_, "a_uv");
    quad_tex_loc_ = glGetUniformLocation(quad_program_, "u_tex");
}

GLuint IconPickerWidget::get_or_load_png_texture(const std::string& path) const {
    auto it = tex_cache_.find(path);
    if (it != tex_cache_.end()) {
        return it->second.failed ? 0 : it->second.id;
    }
    GLuint tex = load_rgba_png_texture(path);
    tex_cache_[path] = GlTextureEntry{tex, tex == 0};
    return tex;
}

void IconPickerWidget::draw_textured_quad(
    int screen_w,
    int screen_h,
    nao::model::Rect r,
    GLuint tex_id
) const {
    ensure_quad_shader();
    if (quad_program_ == 0 || tex_id == 0 || screen_w <= 0 || screen_h <= 0) {
        return;
    }

    const float x0 = (static_cast<float>(r.x) / static_cast<float>(screen_w)) * 2.0f - 1.0f;
    const float x1 = (static_cast<float>(r.x + r.w) / static_cast<float>(screen_w)) * 2.0f - 1.0f;
    const float y0 = 1.0f - (static_cast<float>(r.y) / static_cast<float>(screen_h)) * 2.0f;
    const float y1 = 1.0f - (static_cast<float>(r.y + r.h) / static_cast<float>(screen_h)) * 2.0f;

    const float verts[] = {
        x0, y0, 0.0f, 0.0f,
        x1, y0, 1.0f, 0.0f,
        x0, y1, 0.0f, 1.0f,
        x1, y1, 1.0f, 1.0f,
    };

    GLboolean blend_was = glIsEnabled(GL_BLEND);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glUseProgram(quad_program_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex_id);
    glUniform1i(quad_tex_loc_, 0);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glVertexAttribPointer(quad_pos_loc_, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), verts);
    glEnableVertexAttribArray(quad_pos_loc_);
    glVertexAttribPointer(quad_uv_loc_, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), verts + 2);
    glEnableVertexAttribArray(quad_uv_loc_);

    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    glDisableVertexAttribArray(quad_pos_loc_);
    glDisableVertexAttribArray(quad_uv_loc_);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);

    if (!blend_was) {
        glDisable(GL_BLEND);
    }
}

void IconPickerWidget::draw(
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
) const {
    if (!open_ || !shader.valid()) {
        return;
    }

    const Layout layout = compute_layout();
    shader.draw_rect(screen_w, screen_h, bounds_.x, bounds_.y, bounds_.w, bounds_.h, accent_color);
    shader.draw_rect(
        screen_w,
        screen_h,
        bounds_.x + 2,
        bounds_.y + 2,
        std::max(1, bounds_.w - 4),
        std::max(1, bounds_.h - 4),
        RgbaColor{0.08f, 0.11f, 0.16f, 0.99f}
    );

    if (font_atlas == nullptr || !font_atlas->valid()) {
        return;
    }

    const float fh = static_cast<float>(font_atlas->pixel_height());
    const std::string header =
        "Select icon (" + app_id_ + ") - " + std::to_string(filtered_indices_.size()) + " matches";
    font_atlas->draw_text(
        screen_w,
        screen_h,
        header,
        static_cast<float>(bounds_.x + 12),
        static_cast<float>(bounds_.y + 7),
        text_color
    );

    // Search/filter box + Clear button
    shader.draw_rect(
        screen_w,
        screen_h,
        layout.filter_rect.x,
        layout.filter_rect.y,
        layout.filter_rect.w,
        layout.filter_rect.h,
        focus_ == FocusField::Filter ? accent_color : border_color
    );
    shader.draw_rect(
        screen_w,
        screen_h,
        layout.filter_rect.x + 1,
        layout.filter_rect.y + 1,
        std::max(1, layout.filter_rect.w - 2),
        std::max(1, layout.filter_rect.h - 2),
        RgbaColor{0.12f, 0.15f, 0.21f, 0.99f}
    );
    const std::string filter_text = filter_query_.empty()
        ? std::string{"Filter by app name..."}
        : filter_query_;
    font_atlas->draw_text(
        screen_w,
        screen_h,
        filter_text,
        static_cast<float>(layout.filter_rect.x + 8),
        static_cast<float>(layout.filter_rect.y) + (static_cast<float>(layout.filter_rect.h) - fh) * 0.5f,
        filter_query_.empty() ? value_color : text_color
    );
    if (focus_ == FocusField::Filter) {
        const std::string pre = filter_query_.substr(0, std::min(filter_cursor_, filter_query_.size()));
        const float cx = static_cast<float>(layout.filter_rect.x + 8) + font_atlas->measure_text_width(pre);
        shader.draw_rect(screen_w, screen_h, static_cast<int>(cx), layout.filter_rect.y + 6, 2, layout.filter_rect.h - 12, accent_color);
    }

    shader.draw_rect(screen_w, screen_h, layout.clear_rect.x, layout.clear_rect.y, layout.clear_rect.w, layout.clear_rect.h, border_color);
    shader.draw_rect(
        screen_w,
        screen_h,
        layout.clear_rect.x + 1,
        layout.clear_rect.y + 1,
        std::max(1, layout.clear_rect.w - 2),
        std::max(1, layout.clear_rect.h - 2),
        clear_hovered_ ? nav_active_bg : row_hover_bg
    );
    const std::string clear_lbl = "Clear";
    const float cw = font_atlas->measure_text_width(clear_lbl);
    font_atlas->draw_text(
        screen_w,
        screen_h,
        clear_lbl,
        static_cast<float>(layout.clear_rect.x) + (static_cast<float>(layout.clear_rect.w) - cw) * 0.5f,
        static_cast<float>(layout.clear_rect.y) + (static_cast<float>(layout.clear_rect.h) - fh) * 0.5f,
        text_color
    );

    // Tile grid
    const int stride = layout.tile_size + layout.gap;
    for (int r = 0; r < layout.visible_rows; ++r) {
        const int actual_row = r + scroll_rows_;
        if (actual_row >= layout.total_rows) {
            break;
        }
        for (int c = 0; c < layout.cols; ++c) {
            const std::size_t f_idx =
                static_cast<std::size_t>(actual_row) * static_cast<std::size_t>(layout.cols) +
                static_cast<std::size_t>(c);
            if (f_idx >= filtered_indices_.size()) {
                break;
            }
            const IconCandidate& cand = all_candidates_[filtered_indices_[f_idx]];
            const int tx = layout.grid_rect.x + c * stride;
            const int ty = layout.grid_rect.y + r * stride;
            const bool is_hover = (static_cast<int>(f_idx) == hover_tile_);
            const bool is_selected = (cand.path == custom_path_);

            shader.draw_rect(
                screen_w,
                screen_h,
                tx,
                ty,
                layout.tile_size,
                layout.tile_size,
                is_selected ? accent_color : (is_hover ? RgbaColor{0.62f, 0.80f, 1.0f, 0.95f} : border_color)
            );
            shader.draw_rect(
                screen_w,
                screen_h,
                tx + 1,
                ty + 1,
                layout.tile_size - 2,
                layout.tile_size - 2,
                is_hover ? row_hover_bg : row_bg
            );

            const GLuint tex = get_or_load_png_texture(cand.path);
            if (tex != 0) {
                const int pad = 8;
                const int label_reserve = 14;
                const int img_size = std::max(16, std::min(layout.tile_size - pad * 2, layout.tile_size - label_reserve - 6));
                const int ix = tx + (layout.tile_size - img_size) / 2;
                const int iy = ty + 4;
                draw_textured_quad(screen_w, screen_h, nao::model::Rect{ix, iy, img_size, img_size}, tex);
            } else {
                const std::string fallback = to_lower_copy(fs::path(cand.path).extension().string()) == ".svg" ? "SVG" : "?";
                const float fw = font_atlas->measure_text_width(fallback);
                font_atlas->draw_text(
                    screen_w,
                    screen_h,
                    fallback,
                    static_cast<float>(tx) + (static_cast<float>(layout.tile_size) - fw) * 0.5f,
                    static_cast<float>(ty) + 14.0f,
                    value_color
                );
            }

            const std::string label = short_icon_label(cand);
            const float tw = font_atlas->measure_text_width(label);
            font_atlas->draw_text(
                screen_w,
                screen_h,
                label,
                static_cast<float>(tx) + std::max(2.0f, (static_cast<float>(layout.tile_size) - tw) * 0.5f),
                static_cast<float>(ty + layout.tile_size) - fh - 2.0f,
                text_color
            );
        }
    }

    // Divider + custom path + Apply
    shader.draw_rect(screen_w, screen_h, bounds_.x + 10, layout.path_rect.y - 8, std::max(1, bounds_.w - 20), 1, border_color);

    shader.draw_rect(screen_w, screen_h, layout.path_rect.x, layout.path_rect.y, layout.path_rect.w, layout.path_rect.h, focus_ == FocusField::Path ? accent_color : border_color);
    shader.draw_rect(
        screen_w,
        screen_h,
        layout.path_rect.x + 1,
        layout.path_rect.y + 1,
        std::max(1, layout.path_rect.w - 2),
        std::max(1, layout.path_rect.h - 2),
        RgbaColor{0.12f, 0.15f, 0.21f, 0.99f}
    );

    const std::string display_path = custom_path_.empty() ? std::string{"Enter icon path..."} : custom_path_;
    font_atlas->draw_text(
        screen_w,
        screen_h,
        display_path,
        static_cast<float>(layout.path_rect.x + 8),
        static_cast<float>(layout.path_rect.y) + (static_cast<float>(layout.path_rect.h) - fh) * 0.5f,
        custom_path_.empty() ? value_color : text_color
    );

    if (focus_ == FocusField::Path) {
        const std::string pre = custom_path_.substr(0, std::min(path_cursor_, custom_path_.size()));
        const float cx = static_cast<float>(layout.path_rect.x + 8) + font_atlas->measure_text_width(pre);
        shader.draw_rect(screen_w, screen_h, static_cast<int>(cx), layout.path_rect.y + 6, 2, layout.path_rect.h - 12, accent_color);
    }

    shader.draw_rect(screen_w, screen_h, layout.apply_rect.x, layout.apply_rect.y, layout.apply_rect.w, layout.apply_rect.h, accent_color);
    shader.draw_rect(
        screen_w,
        screen_h,
        layout.apply_rect.x + 1,
        layout.apply_rect.y + 1,
        std::max(1, layout.apply_rect.w - 2),
        std::max(1, layout.apply_rect.h - 2),
        apply_hovered_ ? nav_active_bg : row_hover_bg
    );
    const std::string apply_lbl = "Apply";
    const float aw = font_atlas->measure_text_width(apply_lbl);
    font_atlas->draw_text(
        screen_w,
        screen_h,
        apply_lbl,
        static_cast<float>(layout.apply_rect.x) + (static_cast<float>(layout.apply_rect.w) - aw) * 0.5f,
        static_cast<float>(layout.apply_rect.y) + (static_cast<float>(layout.apply_rect.h) - fh) * 0.5f,
        text_color
    );
}

} // namespace nao::shell