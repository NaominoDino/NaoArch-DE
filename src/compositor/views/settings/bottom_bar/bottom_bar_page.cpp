#include "compositor/views/settings/bottom_bar/bottom_bar_page.hpp"
#include "compositor/hover.hpp"

namespace nao::shell {
    namespace {
        int shape_index(SlotShape s) noexcept {
            return s == SlotShape::Circle ? 1 : 0;
        }

        SlotShape shape_from_index(int idx) noexcept {
            return idx == 1 ? SlotShape::Circle : SlotShape::Box;
        }

        int bg_mode_index(BarBackgroundMode m) noexcept {
            return m == BarBackgroundMode::Spatial ? 1 : 0;
        }

        BarBackgroundMode bg_mode_from_index(int idx) noexcept {
            return idx == 1 ? BarBackgroundMode::Spatial : BarBackgroundMode::Full;
        }
    } // namespace

    void BottomBarPageBuilder::build(PageBuildContext& ctx, int& io_raw_y) const {
        BottomBarConfig* cfg = &ctx.bar_cfg;
        const auto notify = ctx.notify_bar_changed;

        append_setting_row(
            ctx,
            io_raw_y,
            "bar.enabled",
            "Enabled",
            cfg->enabled ? "true" : "false"
        );
        append_setting_dropdown(
            ctx,
            io_raw_y,
            "style.shape",
            "Slot Shape",
            {"box", "circle"},
            shape_index(cfg->shape),
            [cfg, notify](int idx, const std::string&) {
                cfg->shape = shape_from_index(idx);
                if (notify) {
                    notify();
                }
            }
        );
        append_setting_slider(
            ctx,
            io_raw_y,
            "bar.transparency",
            "Transparency",
            0,
            100,
            cfg->transparency,
            5,
            "%",
            [cfg, notify](int val) {
                cfg->transparency = val;
                if (notify) {
                    notify();
                }
            }
        );
        append_setting_dropdown(
            ctx,
            io_raw_y,
            "bar.background_mode",
            "Background",
            {"full", "spatial"},
            bg_mode_index(cfg->background_mode),
            [cfg, notify](int idx, const std::string&) {
                cfg->background_mode = bg_mode_from_index(idx);
                if (notify) {
                    notify();
                }
            }
        );
        append_setting_dropdown(
            ctx,
            io_raw_y,
            "style.hover_style",
            "Hover Style",
            {"pill", "outline", "corners"},
            hover_style_to_index(cfg->hover_style),
            [cfg, notify](int idx, const std::string&) {
                cfg->hover_style = hover_style_from_index(idx);
                if (notify) {
                    notify();
                }
            }
        );
        append_setting_slider(
            ctx,
            io_raw_y,
            "bar.height",
            "Bar Height",
            48,
            84,
            cfg->height,
            4,
            " px",
            [cfg, notify](int val) {
                cfg->height = val;
                if (notify) {
                    notify();
                }
            }
        );
        append_setting_slider(
            ctx,
            io_raw_y,
            "bar.icon_size",
            "Icon Size",
            28,
            52,
            cfg->icon_size,
            4,
            " px",
            [cfg, notify](int val) {
                cfg->icon_size = val;
                if (notify) {
                    notify();
                }
            }
        );
        append_setting_slider(
            ctx,
            io_raw_y,
            "bar.spacing",
            "Slot Spacing",
            8,
            28,
            cfg->spacing,
            2,
            " px",
            [cfg, notify](int val) {
                cfg->spacing = val;
                if (notify) {
                    notify();
                }
            }
        );
    }
} // namespace nao::shell