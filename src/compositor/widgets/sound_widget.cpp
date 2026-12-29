#include "compositor/widgets/sound_widget.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace nao::shell {
    namespace {
        constexpr int kPanelWidth = 380;
        constexpr int kApproxCharWidth = 9;  // raise if text still overflows
        constexpr int kPadding = 12;
        constexpr int kHeaderHeight = 26;
        constexpr int kMuteButtonWidth = 64;
        constexpr int kTrackHeight = 10;
        constexpr int kThumbWidth = 14;
        constexpr int kThumbHeight = 20;
        constexpr int kRowHeight = 28;
        constexpr int kRowGap = 6;
        constexpr int kSectionGap = 10;

        // Cuts the middle so the start and a suffix like "(no access)" stay visible.
        // Counts UTF-8 characters, so accented letters are never split.
        std::string fit_text(const std::string& text, int width_px) {
            std::vector<size_t> starts;
            for (size_t i = 0; i < text.size(); ++i) {
                if ((static_cast<unsigned char>(text[i]) & 0xC0) != 0x80) starts.push_back(i);
            }
            const size_t max_chars = static_cast<size_t>(std::max(8, width_px / kApproxCharWidth));
            if (starts.size() <= max_chars) return text;
            const size_t tail = (max_chars - 3) / 2;
            const size_t head = max_chars - 3 - tail;
            return text.substr(0, starts[head]) + "..." + text.substr(starts[starts.size() - tail]);
        }
    } // namespace

    nao::model::SoundPopupLayout SoundWidget::compute_popup_layout(
        const nao::model::Rect& pill_rect,
        const nao::model::Rect& screen_bounds,
        const nao::model::SoundState& state
    ) {
        nao::model::SoundPopupLayout layout{};

        const int device_count = static_cast<int>(state.devices.size());
        const int devices_height = device_count > 0
            ? (device_count * kRowHeight + (device_count - 1) * kRowGap)
            : kRowHeight;

        const int panel_w = std::min(kPanelWidth, std::max(180, screen_bounds.w - 16));
        const int panel_h =
            kPadding + kHeaderHeight + kSectionGap + kThumbHeight + kSectionGap + devices_height + kPadding;

        int panel_x = pill_rect.x + pill_rect.w - panel_w;
        panel_x = std::clamp(
            panel_x,
            screen_bounds.x + 8,
            std::max(screen_bounds.x + 8, screen_bounds.x + screen_bounds.w - panel_w - 8)
        );

        int panel_y = pill_rect.y + pill_rect.h + 6;
        panel_y = std::clamp(
            panel_y,
            screen_bounds.y + 8,
            std::max(screen_bounds.y + 8, screen_bounds.y + screen_bounds.h - panel_h - 8)
        );

        layout.panel = nao::model::Rect{panel_x, panel_y, panel_w, panel_h};

        const int inner_x = panel_x + kPadding;
        const int inner_w = std::max(40, panel_w - 2 * kPadding);

        layout.mute_button = nao::model::Rect{
            panel_x + panel_w - kPadding - kMuteButtonWidth,
            panel_y + kPadding,
            kMuteButtonWidth,
            kHeaderHeight
        };

        layout.header = nao::model::Rect{
            inner_x,
            panel_y + kPadding,
            std::max(20, layout.mute_button.x - inner_x - 8),
            kHeaderHeight
        };

        const int slider_y = panel_y + kPadding + kHeaderHeight + kSectionGap;
        layout.track = nao::model::Rect{
            inner_x,
            slider_y + (kThumbHeight - kTrackHeight) / 2,
            inner_w,
            kTrackHeight
        };

        const int clamped_pct = std::clamp(state.volume_percent, 0, 100);
        const double ratio = static_cast<double>(clamped_pct) / 100.0;
        const int fill_w = static_cast<int>(std::lround(ratio * static_cast<double>(layout.track.w)));
        layout.fill = nao::model::Rect{
            layout.track.x,
            layout.track.y,
            std::clamp(fill_w, 0, layout.track.w),
            layout.track.h
        };

        const int thumb_center_x = layout.track.x + layout.fill.w;
        layout.thumb = nao::model::Rect{
            std::clamp(
                thumb_center_x - kThumbWidth / 2,
                layout.track.x,
                std::max(layout.track.x, layout.track.x + layout.track.w - kThumbWidth)
            ),
            slider_y,
            kThumbWidth,
            kThumbHeight
        };

        layout.device_rows.clear();
        const int list_y = slider_y + kThumbHeight + kSectionGap;
        if (state.devices.empty()) {
            layout.device_rows.push_back(nao::model::SoundDeviceRowLayout{
                {},
                nao::model::Rect{inner_x, list_y, inner_w, kRowHeight}
            });
        } else {
            layout.device_rows.reserve(state.devices.size());
            int cur_y = list_y;
            for (const auto& dev : state.devices) {
                layout.device_rows.push_back(nao::model::SoundDeviceRowLayout{
                    dev.id,
                    nao::model::Rect{inner_x, cur_y, inner_w, kRowHeight}
                });
                cur_y += kRowHeight + kRowGap;
            }
        }

        return layout;
    }

    bool SoundWidget::hit_test_pill(const nao::model::Rect& pill_rect, double px, double py) noexcept {
        return pill_rect.w > 0 && pill_rect.h > 0 && pill_rect.contains(px, py);
    }

    bool SoundWidget::hit_test_popup(const nao::model::SoundPopupLayout& layout, double px, double py) noexcept {
        return layout.panel.w > 0 && layout.panel.h > 0 && layout.panel.contains(px, py);
    }

    bool SoundWidget::hit_test_mute_button(
        const nao::model::SoundPopupLayout& layout,
        double px,
        double py
    ) noexcept {
        return layout.mute_button.w > 0 && layout.mute_button.h > 0 &&
               layout.mute_button.contains(px, py);
    }

    std::string SoundWidget::hit_test_device_row(
        const nao::model::SoundPopupLayout& layout,
        double px,
        double py
    ) {
        for (const auto& row : layout.device_rows) {
            if (!row.id.empty() && row.rect.contains(px, py)) {
                return row.id;
            }
        }
        return {};
    }

    int SoundWidget::percent_from_track_x(const nao::model::Rect& track, double px) noexcept {
        if (track.w <= 0) {
            return 0;
        }
        const double norm = std::clamp(
            (px - static_cast<double>(track.x)) / static_cast<double>(track.w),
            0.0,
            1.0
        );
        return static_cast<int>(std::lround(norm * 100.0));
    }

    void SoundWidget::draw_popup(
        int screen_w,
        int screen_h,
        const nao::model::SoundPopupLayout& layout,
        SettingsWindowShader& shader,
        const nao::model::SoundState& state,
        const nao::render::FontAtlas* font_atlas,
        float alpha
    ) {
        if (!state.popup_open || !shader.valid() || layout.panel.w <= 0 || layout.panel.h <= 0) {
            return;
        }

        const float clamped_alpha = std::clamp(alpha, 0.0f, 1.0f);
        auto draw_rect = [&](const nao::model::Rect& r, float cr, float cg, float cb, float ca) {
            if (r.w <= 0 || r.h <= 0) {
                return;
            }
            shader.draw_rect(
                screen_w,
                screen_h,
                r.x,
                r.y,
                r.w,
                r.h,
                RgbaColor{cr, cg, cb, ca * clamped_alpha}
            );
        };

        // Panel backdrop & border
        draw_rect(layout.panel, 0.09f, 0.11f, 0.15f, 0.96f);
        draw_rect(nao::model::Rect{layout.panel.x, layout.panel.y, layout.panel.w, 1}, 0.28f, 0.34f, 0.44f, 0.9f);

        // Mute button
        if (state.muted) {
            draw_rect(layout.mute_button, 0.55f, 0.20f, 0.24f, 0.92f);
        } else {
            draw_rect(layout.mute_button, 0.18f, 0.24f, 0.32f, 0.92f);
        }

        // Volume track, fill, thumb
        draw_rect(layout.track, 0.16f, 0.20f, 0.26f, 0.95f);
        if (!state.muted) {
            draw_rect(layout.fill, 0.25f, 0.62f, 0.95f, 0.98f);
        }
        draw_rect(layout.thumb, 0.92f, 0.95f, 0.99f, 1.0f);

        // Device rows
        for (size_t i = 0; i < layout.device_rows.size(); ++i) {
            const auto& row = layout.device_rows[i];
            const bool is_active = (i < state.devices.size()) && state.devices[i].active;
            if (is_active) {
                draw_rect(row.rect, 0.18f, 0.36f, 0.56f, 0.92f);
            } else {
                draw_rect(row.rect, 0.13f, 0.16f, 0.22f, 0.85f);
            }
        }

        if (font_atlas != nullptr && font_atlas->valid()) {
            const std::string title =
                "SND " + std::to_string(std::clamp(state.volume_percent, 0, 100)) + "%";
            font_atlas->draw_text(
                screen_w,
                screen_h,
                title,
                static_cast<float>(layout.header.x),
                static_cast<float>(layout.header.y + 18),
                RgbaColor{0.95f, 0.97f, 1.0f, clamped_alpha}
            );

            const std::string mute_label = state.muted ? "MUTED" : "MUTE";
            font_atlas->draw_text(
                screen_w,
                screen_h,
                mute_label,
                static_cast<float>(layout.mute_button.x + 10),
                static_cast<float>(layout.mute_button.y + 18),
                RgbaColor{1.0f, 1.0f, 1.0f, clamped_alpha}
            );

            if (state.devices.empty() && !layout.device_rows.empty()) {
                const auto& r = layout.device_rows.front().rect;
                font_atlas->draw_text(
                    screen_w,
                    screen_h,
                    "No audio sinks found",
                    static_cast<float>(r.x + 10),
                    static_cast<float>(r.y + 19),
                    RgbaColor{0.72f, 0.78f, 0.86f, clamped_alpha}
                );
            } else {
                for (size_t i = 0; i < layout.device_rows.size() && i < state.devices.size(); ++i) {
                    const auto& row = layout.device_rows[i];
                    const auto& dev = state.devices[i];
                    const std::string prefix = dev.active ? "[*] " : "[ ] ";
                    font_atlas->draw_text(
                        screen_w,
                        screen_h,
                        fit_text(prefix + dev.label, row.rect.w - 20),
                        static_cast<float>(row.rect.x + 10),
                        static_cast<float>(row.rect.y + 19),
                        dev.active
                            ? RgbaColor{1.0f, 1.0f, 1.0f, clamped_alpha}
                            : RgbaColor{0.85f, 0.89f, 0.94f, clamped_alpha}
                    );
                }
            }
        }
    }
} // namespace nao::shell