#include "shell/bottom_bar/bottom_bar.hpp"
#include "shell/bottom_bar/bottom_bar_spatial.hpp"
#include "shell/icon_paths.hpp"
#include "stb_image.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace nao::shell {
    namespace {

    std::string to_lower_ext(const std::string& path) {
        std::string ext = fs::path(path).extension().string();
        for (char& ch : ext) {
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
        return ext;
    }

    std::string read_desktop_icon_name(const fs::path& desktop_file) {
        std::ifstream in(desktop_file);
        std::string line;
        while (std::getline(in, line)) {
            if (line.rfind("Icon=", 0) == 0) {
                const std::string parsed = line.substr(5);
                if (!parsed.empty()) {
                    return parsed;
                }
            }
        }
        return {};
    }

    std::string find_icon_in_search_roots(std::string_view icon_name) {
        if (icon_name.empty()) {
            return {};
        }
        if (fs::exists(icon_name)) {
            return std::string(icon_name);
        }

        for (const auto& root : icon_paths::kSearchRoots) {
            if (!fs::exists(root)) {
                continue;
            }
            for (const auto& ext : icon_paths::kExtensions) {
                const fs::path candidate = root / (std::string(icon_name) + ext);
                if (fs::exists(candidate)) {
                    return candidate.string();
                }
            }
        }
        return {};
    }

    std::string resolve_system_icon_path(const nao::model::AppConfigItem& app) {
        if (!app.icon.empty() && fs::exists(app.icon)) {
            return app.icon;
        }

        std::string icon_name = app.icon;
        const char* home_env = std::getenv("HOME");
        const std::vector<fs::path> desktop_dirs = {
            home_env ? fs::path(home_env) / ".local/share/applications" : fs::path{},
            "/usr/share/applications"
        };

        const auto desktop_names = icon_paths::build_desktop_candidates(app.id, app.exec, icon_name);
        for (const auto& dir : desktop_dirs) {
            if (dir.empty() || !fs::exists(dir)) {
                continue;
            }
            for (const auto& name : desktop_names) {
                const fs::path desktop_file = dir / name;
                if (!fs::exists(desktop_file)) {
                    continue;
                }
                const std::string parsed = read_desktop_icon_name(desktop_file);
                if (!parsed.empty()) {
                    icon_name = parsed;
                    break;
                }
            }
        }

        return find_icon_in_search_roots(icon_name);
    }

    GLuint upload_rgba_texture(const stbi_uc* pixels, int w, int h) {
        GLuint tex = 0;
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        glBindTexture(GL_TEXTURE_2D, 0);
        return tex;
    }

    } // namespace

    BottomBar::BottomBar(
        int screen_w,
        int screen_h,
        const std::vector<nao::model::AppConfigItem>& apps,
        const BottomBarConfig& config
    )
        : screen_w_(screen_w), screen_h_(screen_h), config_(config) {
        set_transparency(config_.transparency);
        try {
            painter_ = std::make_unique<BottomBarPainter>(screen_w_, screen_h_, config_);
            load_icons(apps);
        } catch (...) {
            cleanup_textures();
            painter_.reset();
            throw;
        }
    }

    BottomBar::~BottomBar() {
        cleanup_textures();
    }

    void BottomBar::set_screen_size(int screen_w, int screen_h) noexcept {
        screen_w_ = screen_w;
        screen_h_ = screen_h;
        if (painter_) {
            painter_->set_screen_size(screen_w_, screen_h_);
        }
    }

    void BottomBar::set_config(const BottomBarConfig& config) noexcept {
        config_ = config;
        set_transparency(config_.transparency);
        if (painter_) {
            painter_->set_config(config_);
        }
    }

    void BottomBar::set_transparency(int transparency_percent) noexcept {
        config_.transparency = std::clamp(transparency_percent, 0, 100);
    }

    void BottomBar::set_hovered_slot(std::string slot_id) {
        hovered_slot_id_ = std::move(slot_id);
    }

    BottomBarClickAction BottomBar::handle_slot_click(
        const std::vector<nao::model::AppSlot>& app_slots,
        double px,
        double py
    ) {
        BottomBarClickAction result{};
        if (!config_.enabled) {
            return result;
        }

        const nao::model::AppSlot* clicked = nullptr;
        for (const auto& slot : app_slots) {
            if (slot.rect.w > 0 && slot.rect.h > 0 && slot.rect.contains(px, py)) {
                clicked = &slot;
                break;
            }
        }
        if (clicked == nullptr) {
            return result;
        }

        if (restore_resolver_) {
            const std::string existing_id = restore_resolver_(*clicked);
            if (!existing_id.empty()) {
                bool restored = true;
                if (restore_executor_) {
                    restored = restore_executor_(existing_id);
                }
                if (restored) {
                    set_hovered_slot({});
                    result.restored_existing = true;
                    result.restored_window_id = existing_id;
                    return result;
                }
            }
        }

        if (!clicked->exec.empty()) {
            result.launch_command = clicked->exec;
            if (launch_executor_) {
                launch_executor_(clicked->exec);
            }
        }
        return result;
    }

    void BottomBar::load_icons(const std::vector<nao::model::AppConfigItem>& apps) {
        icon_textures_.assign(apps.size(), 0);

        for (size_t i = 0; i < apps.size(); ++i) {
            const std::string resolved_path = apps[i].custom
                ? apps[i].icon
                : resolve_system_icon_path(apps[i]);

            if (resolved_path.empty()) {
                std::cerr << "BottomBar: no icon resolved for '" << apps[i].id << "'\n";
                continue;
            }

            const std::string ext = to_lower_ext(resolved_path);
            if (ext == ".svg") {
                std::cerr << "BottomBar: SVG icon not yet supported for '" << resolved_path << "'\n";
                continue;
            }
            if (!ext.empty() && !icon_paths::is_stbi_supported_ext(ext)) {
                std::cerr << "BottomBar: unsupported icon extension '" << ext
                          << "' for '" << resolved_path << "'\n";
                continue;
            }

            int w = 0;
            int h = 0;
            int channels = 0;
            stbi_uc* pixels = stbi_load(resolved_path.c_str(), &w, &h, &channels, STBI_rgb_alpha);
            if (!pixels || w <= 0 || h <= 0) {
                std::cerr << "BottomBar: failed to decode icon '" << resolved_path << "'\n";
                if (pixels) {
                    stbi_image_free(pixels);
                }
                continue;
            }

            icon_textures_[i] = upload_rgba_texture(pixels, w, h);
            stbi_image_free(pixels);
        }
    }

    void BottomBar::draw_circle_slot(const nao::model::Rect& rect, const RgbaColor& bg, bool hovered) const {
        const float cx = static_cast<float>(rect.x) + static_cast<float>(rect.w) * 0.5f;
        const float cy = static_cast<float>(rect.y) + static_cast<float>(rect.h) * 0.5f;
        const float radius = static_cast<float>(std::min(rect.w, rect.h)) * 0.5f;

        if (hovered && config_.hover_style == HoverStyle::Pill) {
            painter_->draw_circle_fill(
                cx,
                cy,
                radius + static_cast<float>(config_.hover_padding),
                config_.hover_fill
            );
        }

        painter_->draw_circle_fill(cx, cy, radius, bg);

        if (hovered && config_.hover_style == HoverStyle::Corners) {
            painter_->draw_hover_corners(rect, config_.hover_padding);
        } else if (hovered && config_.hover_style == HoverStyle::Outline) {
            painter_->draw_circle_ring(
                cx,
                cy,
                radius + static_cast<float>(config_.hover_padding) * 0.5f,
                static_cast<float>(std::max(1, config_.corner_thickness)),
                config_.hover_accent
            );
        }
    }

    void BottomBar::draw_box_slot(const nao::model::Rect& rect, const RgbaColor& bg, bool hovered) const {
        if (hovered && config_.hover_style == HoverStyle::Pill) {
            const int pad = config_.hover_padding;
            painter_->draw_rect(
                rect.x - pad,
                rect.y - pad,
                rect.w + pad * 2,
                rect.h + pad * 2,
                config_.hover_fill
            );
        }

        painter_->draw_rect(rect.x, rect.y, rect.w, rect.h, bg);

        if (hovered && config_.hover_style == HoverStyle::Pill) {
            painter_->draw_rect(
                rect.x,
                rect.y + rect.h - config_.accent_height,
                rect.w,
                config_.accent_height,
                config_.hover_accent
            );
        } else if (hovered && config_.hover_style == HoverStyle::Corners) {
            painter_->draw_hover_corners(rect, config_.hover_padding);
        } else if (hovered && config_.hover_style == HoverStyle::Outline) {
            painter_->draw_box_outline(rect, config_.corner_thickness, config_.hover_accent);
        }
    }

    void BottomBar::draw_slot(const nao::model::AppSlot& slot, GLuint icon_tex) const {
        const auto& rect = slot.rect;
        const bool hovered = !hovered_slot_id_.empty() && slot.id == hovered_slot_id_;
        const auto& bg = hovered ? config_.slot_hover_bg : config_.slot_bg;

        if (config_.shape == SlotShape::Circle) {
            draw_circle_slot(rect, bg, hovered);
        } else {
            draw_box_slot(rect, bg, hovered);
        }

        if (icon_tex != 0) {
            const int pad = std::min(rect.w, rect.h) > 12 ? 4 : 1;
            painter_->draw_icon(
                rect.x + pad,
                rect.y + pad,
                std::max(1, rect.w - pad * 2),
                std::max(1, rect.h - pad * 2),
                icon_tex
            );
        }
    }

    void BottomBar::draw(
        const nao::model::Rect& bottom_bar,
        const std::vector<nao::model::AppSlot>& app_slots
    ) const {
        if (!config_.enabled || !painter_ || !painter_->ready() || bottom_bar.empty()) {
            return;
        }

        const RgbaColor bar_bg = apply_transparency(config_.bar_bg, config_.transparency);

        painter_->begin_overlay();

        if (config_.background_mode == BarBackgroundMode::Spatial) {
            const nao::model::Rect spatial_rect =
                compute_spatial_bar_rect(bottom_bar, app_slots, config_);
            if (!spatial_rect.empty()) {
                painter_->draw_rect(
                    spatial_rect.x,
                    spatial_rect.y,
                    spatial_rect.w,
                    spatial_rect.h,
                    bar_bg
                );
            }
        } else {
            painter_->draw_rect(bottom_bar.x, bottom_bar.y, bottom_bar.w, bottom_bar.h, bar_bg);
        }

        for (size_t i = 0; i < app_slots.size(); ++i) {
            const GLuint icon_tex = (i < icon_textures_.size()) ? icon_textures_[i] : 0;
            draw_slot(app_slots[i], icon_tex);
        }

        painter_->end_overlay();
    }

    void BottomBar::cleanup_textures() noexcept {
        for (GLuint tex : icon_textures_) {
            if (tex != 0) {
                glDeleteTextures(1, &tex);
            }
        }
        icon_textures_.clear();
    }

    void BottomBar::set_apps(const std::vector<nao::model::AppConfigItem>& apps) {
        cleanup_textures();
        load_icons(apps);
    }
} // namespace nao::shell