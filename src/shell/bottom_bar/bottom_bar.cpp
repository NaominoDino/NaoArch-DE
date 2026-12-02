#include "shell/bottom_bar/bottom_bar.hpp"
#include "shell/bottom_bar/bottom_bar_shaders.hpp"
#include "shell/icon_paths.hpp"
#include "stb_image.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
    namespace nao::shell {

    namespace {
    GLuint compile_shader(GLenum type, const char* src) {
        GLuint shader = glCreateShader(type);
        if (shader == 0) {
            throw std::runtime_error("BottomBar: glCreateShader failed");
        }
        glShaderSource(shader, 1, &src, nullptr);
        glCompileShader(shader);

        GLint compiled = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
        if (!compiled) {
            char log[512]{};
            glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
            glDeleteShader(shader);
            throw std::runtime_error(std::string("BottomBar: shader compile error: ") + log);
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
            throw std::runtime_error("BottomBar: glCreateProgram failed");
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
            throw std::runtime_error(std::string("BottomBar: program link error: ") + log);
        }
        return prog;
    }

    std::string to_lower_ext(const std::string& path) {
        std::string ext = fs::path(path).extension().string();
        for (char& ch : ext) {
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
        return ext;
    }

    std::string resolve_system_icon_path(const nao::model::AppConfigItem& app) {
        std::string icon_name = app.icon;

        if (!icon_name.empty() && fs::exists(icon_name)) {
            return icon_name;
        }

        const char* home_env = std::getenv("HOME");
        const std::vector<fs::path> desktop_dirs = {
            home_env ? fs::path(home_env) / ".local/share/applications" : fs::path{},
            "/usr/share/applications"
        };

        const auto desktop_names = icon_paths::build_desktop_candidates(
            app.id,
            app.exec,
            icon_name
        );

        for (const auto& dir : desktop_dirs) {
            if (dir.empty() || !fs::exists(dir)) {
                continue;
            }
            for (const auto& name : desktop_names) {
                const fs::path desktop_file = dir / name;
                if (!fs::exists(desktop_file)) {
                    continue;
                }
                std::ifstream in(desktop_file);
                std::string line;
                while (std::getline(in, line)) {
                    if (line.rfind("Icon=", 0) == 0) {
                        const std::string parsed = line.substr(5);
                        if (!parsed.empty()) {
                            icon_name = parsed;
                            break;
                        }
                    }
                }
            }
        }

        if (icon_name.empty()) {
            return {};
        }

        if (fs::exists(icon_name)) {
            return icon_name;
        }

        for (const auto& root : icon_paths::kSearchRoots) {
            if (!fs::exists(root)) {
                continue;
            }
            for (const auto& ext : icon_paths::kExtensions) {
                const fs::path candidate = root / (icon_name + ext);
                if (fs::exists(candidate)) {
                    return candidate.string();
                }
            }
        }

        return {};
    }

    } // namespace

    BottomBar::BottomBar(
        int screen_w,
        int screen_h,
        const std::vector<nao::model::AppConfigItem>& apps,
        const BottomBarConfig& config
    )
        : screen_w_(screen_w), screen_h_(screen_h), config_(config) {
        try {
            init_shaders();
            init_quad();
            load_icons(apps);
        } catch (...) {
            cleanup();
            throw;
        }
    }

    BottomBar::~BottomBar() {
        cleanup();
    }

    void BottomBar::set_screen_size(int screen_w, int screen_h) noexcept {
        screen_w_ = screen_w;
        screen_h_ = screen_h;
    }

    void BottomBar::set_config(const BottomBarConfig& config) {
        config_ = config;
    }

    void BottomBar::set_hovered_slot(std::string slot_id) {
        hovered_slot_id_ = std::move(slot_id);
    }

    void BottomBar::init_shaders() {
        rect_program_ = link_program(
            shaders::kRectVertexShader,
            shaders::kRectFragmentShader
        );
        rect_pos_loc_ = glGetAttribLocation(rect_program_, "a_pos");
        rect_color_loc_ = glGetUniformLocation(rect_program_, "u_color");

        tex_program_ = link_program(
            shaders::kIconVertexShader,
            shaders::kIconFragmentShader
        );
        tex_pos_loc_ = glGetAttribLocation(tex_program_, "a_pos");
        tex_uv_loc_ = glGetAttribLocation(tex_program_, "a_uv");
        tex_sampler_loc_ = glGetUniformLocation(tex_program_, "u_tex");
    }

    void BottomBar::init_quad() {
        const float empty[24]{};
        glGenBuffers(1, &vbo_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferData(GL_ARRAY_BUFFER, sizeof(empty), empty, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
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

            stbi_image_free(pixels);
            icon_textures_[i] = tex;
        }
    }

    void BottomBar::draw_rect(int x, int y, int w, int h, float r, float g, float b, float a) const {
        if (rect_program_ == 0 || vbo_ == 0 || screen_w_ <= 0 || screen_h_ <= 0 || w <= 0 || h <= 0) {
            return;
        }

        const float x0 = (static_cast<float>(x) / static_cast<float>(screen_w_)) * 2.0f - 1.0f;
        const float x1 = (static_cast<float>(x + w) / static_cast<float>(screen_w_)) * 2.0f - 1.0f;
        const float y_top = 1.0f - (static_cast<float>(y) / static_cast<float>(screen_h_)) * 2.0f;
        const float y_bot = 1.0f - (static_cast<float>(y + h) / static_cast<float>(screen_h_)) * 2.0f;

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

    void BottomBar::draw_circle_fill(float cx, float cy, float radius, const RgbaColor& color) const {
        if (rect_program_ == 0 || screen_w_ <= 0 || screen_h_ <= 0 || radius <= 0.0f) {
            return;
        }

        const int segs = std::max(8, config_.circle_segments);
        std::vector<float> verts;
        verts.reserve(static_cast<size_t>(segs + 2) * 2);

        auto push_pt = [&](float px, float py) {
            const float nx = (px / static_cast<float>(screen_w_)) * 2.0f - 1.0f;
            const float ny = 1.0f - (py / static_cast<float>(screen_h_)) * 2.0f;
            verts.push_back(nx);
            verts.push_back(ny);
        };

        push_pt(cx, cy);
        constexpr float kTwoPi = 6.28318530718f;
        for (int i = 0; i <= segs; ++i) {
            const float angle = (kTwoPi * static_cast<float>(i)) / static_cast<float>(segs);
            push_pt(cx + std::cos(angle) * radius, cy + std::sin(angle) * radius);
        }

        GLuint fan_vbo = 0;
        glGenBuffers(1, &fan_vbo);
        glBindBuffer(GL_ARRAY_BUFFER, fan_vbo);
        glBufferData(
            GL_ARRAY_BUFFER,
            static_cast<GLsizeiptr>(verts.size() * sizeof(float)),
            verts.data(),
            GL_STREAM_DRAW
        );

        glUseProgram(rect_program_);
        if (rect_color_loc_ >= 0) {
            glUniform4f(rect_color_loc_, color.r, color.g, color.b, color.a);
        }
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

        glDrawArrays(GL_TRIANGLE_FAN, 0, segs + 2);

        if (rect_pos_loc_ >= 0) {
            glDisableVertexAttribArray(static_cast<GLuint>(rect_pos_loc_));
        }
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glDeleteBuffers(1, &fan_vbo);
    }

    void BottomBar::draw_circle_ring(
        float cx,
        float cy,
        float radius,
        float thickness,
        const RgbaColor& color,
        float start_angle,
        float sweep_angle
    ) const {
        if (rect_program_ == 0 || screen_w_ <= 0 || screen_h_ <= 0 || radius <= 0.0f || thickness <= 0.0f) {
            return;
        }

        const float inner_r = std::max(0.0f, radius - thickness * 0.5f);
        const float outer_r = radius + thickness * 0.5f;
        const int segs = std::max(8, config_.circle_segments);

        std::vector<float> verts;
        verts.reserve(static_cast<size_t>(segs + 1) * 4);

        auto push_pt = [&](float px, float py) {
            const float nx = (px / static_cast<float>(screen_w_)) * 2.0f - 1.0f;
            const float ny = 1.0f - (py / static_cast<float>(screen_h_)) * 2.0f;
            verts.push_back(nx);
            verts.push_back(ny);
        };

        for (int i = 0; i <= segs; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(segs);
            const float angle = start_angle + sweep_angle * t;
            const float cos_a = std::cos(angle);
            const float sin_a = std::sin(angle);

            push_pt(cx + cos_a * inner_r, cy + sin_a * inner_r);
            push_pt(cx + cos_a * outer_r, cy + sin_a * outer_r);
        }

        GLuint ring_vbo = 0;
        glGenBuffers(1, &ring_vbo);
        glBindBuffer(GL_ARRAY_BUFFER, ring_vbo);
        glBufferData(
            GL_ARRAY_BUFFER,
            static_cast<GLsizeiptr>(verts.size() * sizeof(float)),
            verts.data(),
            GL_STREAM_DRAW
        );

        glUseProgram(rect_program_);
        if (rect_color_loc_ >= 0) {
            glUniform4f(rect_color_loc_, color.r, color.g, color.b, color.a);
        }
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

        glDrawArrays(GL_TRIANGLE_STRIP, 0, (segs + 1) * 2);

        if (rect_pos_loc_ >= 0) {
            glDisableVertexAttribArray(static_cast<GLuint>(rect_pos_loc_));
        }
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glDeleteBuffers(1, &ring_vbo);
    }

    void BottomBar::draw_hover_corners(const nao::model::Rect& rect, int pad) const {
        if (config_.shape == SlotShape::Circle) {
            const float cx = static_cast<float>(rect.x) + static_cast<float>(rect.w) * 0.5f;
            const float cy = static_cast<float>(rect.y) + static_cast<float>(rect.h) * 0.5f;
            const float radius = static_cast<float>(std::min(rect.w, rect.h)) * 0.5f + static_cast<float>(pad);
            const float thickness = static_cast<float>(std::max(1, config_.corner_thickness));

            constexpr float kQuarter = 1.57079632679f;
            constexpr float kArcSweep = 0.65f;
            constexpr float kOffsets[4] = {
                -0.325f,
                kQuarter - 0.325f,
                2.0f * kQuarter - 0.325f,
                3.0f * kQuarter - 0.325f,
            };

            for (float start : kOffsets) {
                draw_circle_ring(cx, cy, radius, thickness, config_.corner_color, start, kArcSweep);
            }
            return;
        }

        const int x0 = rect.x - pad;
        const int y0 = rect.y - pad;
        const int x1 = rect.x + rect.w + pad;
        const int y1 = rect.y + rect.h + pad;

        const int len = std::min({config_.corner_length, (x1 - x0) / 2, (y1 - y0) / 2});
        const int t = std::max(1, config_.corner_thickness);
        const auto& c = config_.corner_color;

        // Top-left
        draw_rect(x0, y0, len, t, c.r, c.g, c.b, c.a);
        draw_rect(x0, y0, t, len, c.r, c.g, c.b, c.a);

        // Top-right
        draw_rect(x1 - len, y0, len, t, c.r, c.g, c.b, c.a);
        draw_rect(x1 - t, y0, t, len, c.r, c.g, c.b, c.a);

        // Bottom-left
        draw_rect(x0, y1 - t, len, t, c.r, c.g, c.b, c.a);
        draw_rect(x0, y1 - len, t, len, c.r, c.g, c.b, c.a);

        // Bottom-right
        draw_rect(x1 - len, y1 - t, len, t, c.r, c.g, c.b, c.a);
        draw_rect(x1 - t, y1 - len, t, len, c.r, c.g, c.b, c.a);
    }

    void BottomBar::draw_icon(int x, int y, int w, int h, GLuint texture) const {
        if (tex_program_ == 0 || vbo_ == 0 || texture == 0 || screen_w_ <= 0 || screen_h_ <= 0 || w <= 0 || h <= 0) {
            return;
        }

        const float x0 = (static_cast<float>(x) / static_cast<float>(screen_w_)) * 2.0f - 1.0f;
        const float x1 = (static_cast<float>(x + w) / static_cast<float>(screen_w_)) * 2.0f - 1.0f;
        const float y_top = 1.0f - (static_cast<float>(y) / static_cast<float>(screen_h_)) * 2.0f;
        const float y_bot = 1.0f - (static_cast<float>(y + h) / static_cast<float>(screen_h_)) * 2.0f;

        const float verts[] = {
            x0, y_top, 0.0f, 0.0f,
            x0, y_bot, 0.0f, 1.0f,
            x1, y_bot, 1.0f, 1.0f,

            x0, y_top, 0.0f, 0.0f,
            x1, y_bot, 1.0f, 1.0f,
            x1, y_top, 1.0f, 0.0f,
        };

        glUseProgram(tex_program_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        if (tex_sampler_loc_ >= 0) {
            glUniform1i(tex_sampler_loc_, 0);
        }

        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);

        constexpr GLsizei stride = static_cast<GLsizei>(4 * sizeof(float));
        if (tex_pos_loc_ >= 0) {
            glEnableVertexAttribArray(static_cast<GLuint>(tex_pos_loc_));
            glVertexAttribPointer(
                static_cast<GLuint>(tex_pos_loc_),
                2,
                GL_FLOAT,
                GL_FALSE,
                stride,
                reinterpret_cast<const void*>(0)
            );
        }
        if (tex_uv_loc_ >= 0) {
            glEnableVertexAttribArray(static_cast<GLuint>(tex_uv_loc_));
            glVertexAttribPointer(
                static_cast<GLuint>(tex_uv_loc_),
                2,
                GL_FLOAT,
                GL_FALSE,
                stride,
                reinterpret_cast<const void*>(2 * sizeof(float))
            );
        }

        glDrawArrays(GL_TRIANGLES, 0, 6);

        if (tex_pos_loc_ >= 0) {
            glDisableVertexAttribArray(static_cast<GLuint>(tex_pos_loc_));
        }
        if (tex_uv_loc_ >= 0) {
            glDisableVertexAttribArray(static_cast<GLuint>(tex_uv_loc_));
        }
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    void BottomBar::draw(
        const nao::model::Rect& bottom_bar,
        const std::vector<nao::model::AppSlot>& app_slots
    ) const {
        if (!config_.enabled || rect_program_ == 0 || vbo_ == 0 || bottom_bar.w <= 0 || bottom_bar.h <= 0) {
            return;
        }

        glDisable(GL_DEPTH_TEST);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        draw_rect(
            bottom_bar.x, bottom_bar.y, bottom_bar.w, bottom_bar.h,
            config_.bar_bg.r, config_.bar_bg.g, config_.bar_bg.b, config_.bar_bg.a
        );

        for (size_t i = 0; i < app_slots.size(); ++i) {
            const auto& slot = app_slots[i];
            const auto& rect = slot.rect;
            const bool hovered = !hovered_slot_id_.empty() && slot.id == hovered_slot_id_;
            const auto& bg = hovered ? config_.slot_hover_bg : config_.slot_bg;

            if (config_.shape == SlotShape::Circle) {
                const float cx = static_cast<float>(rect.x) + static_cast<float>(rect.w) * 0.5f;
                const float cy = static_cast<float>(rect.y) + static_cast<float>(rect.h) * 0.5f;
                const float radius = static_cast<float>(std::min(rect.w, rect.h)) * 0.5f;

                if (hovered && config_.hover_style == HoverStyle::Pill) {
                    draw_circle_fill(
                        cx, cy,
                        radius + static_cast<float>(config_.hover_padding),
                        config_.hover_fill
                    );
                }

                draw_circle_fill(cx, cy, radius, bg);

                if (hovered && config_.hover_style == HoverStyle::Corners) {
                    draw_hover_corners(rect, config_.hover_padding);
                } else if (hovered && config_.hover_style == HoverStyle::Outline) {
                    draw_circle_ring(
                        cx, cy,
                        radius + static_cast<float>(config_.hover_padding) * 0.5f,
                        static_cast<float>(std::max(1, config_.corner_thickness)),
                        config_.hover_accent
                    );
                }
            } else {
                if (hovered && config_.hover_style == HoverStyle::Pill) {
                    const int pad = config_.hover_padding;
                    draw_rect(
                        rect.x - pad, rect.y - pad, rect.w + pad * 2, rect.h + pad * 2,
                        config_.hover_fill.r, config_.hover_fill.g, config_.hover_fill.b, config_.hover_fill.a
                    );
                }

                draw_rect(rect.x, rect.y, rect.w, rect.h, bg.r, bg.g, bg.b, bg.a);

                if (hovered && config_.hover_style == HoverStyle::Pill) {
                    draw_rect(
                        rect.x,
                        rect.y + rect.h - config_.accent_height,
                        rect.w,
                        config_.accent_height,
                        config_.hover_accent.r, config_.hover_accent.g, config_.hover_accent.b, config_.hover_accent.a
                    );
                } else if (hovered && config_.hover_style == HoverStyle::Corners) {
                    draw_hover_corners(rect, config_.hover_padding);
                } else if (hovered && config_.hover_style == HoverStyle::Outline) {
                    const int t = std::max(1, config_.corner_thickness);
                    const auto& c = config_.hover_accent;
                    draw_rect(rect.x, rect.y, rect.w, t, c.r, c.g, c.b, c.a);
                    draw_rect(rect.x, rect.y + rect.h - t, rect.w, t, c.r, c.g, c.b, c.a);
                    draw_rect(rect.x, rect.y, t, rect.h, c.r, c.g, c.b, c.a);
                    draw_rect(rect.x + rect.w - t, rect.y, t, rect.h, c.r, c.g, c.b, c.a);
                }
            }

            if (i < icon_textures_.size() && icon_textures_[i] != 0) {
                const int pad = std::min(rect.w, rect.h) > 12 ? 4 : 1;
                draw_icon(
                    rect.x + pad,
                    rect.y + pad,
                    std::max(1, rect.w - pad * 2),
                    std::max(1, rect.h - pad * 2),
                    icon_textures_[i]
                );
            }
        }

        glUseProgram(0);
        glDisable(GL_BLEND);
    }

    void BottomBar::cleanup() noexcept {
        for (GLuint tex : icon_textures_) {
            if (tex != 0) {
                glDeleteTextures(1, &tex);
            }
        }
        icon_textures_.clear();

        if (vbo_ != 0) {
            glDeleteBuffers(1, &vbo_);
            vbo_ = 0;
        }
        if (tex_program_ != 0) {
            glDeleteProgram(tex_program_);
            tex_program_ = 0;
        }
        if (rect_program_ != 0) {
            glDeleteProgram(rect_program_);
            rect_program_ = 0;
        }
    }
} // namespace nao::shell