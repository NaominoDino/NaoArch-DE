#include "compositor/views/settings/display_page.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

namespace nao::shell {
    namespace {
        struct OptionList {
            std::vector<std::string> items;
            int selected_index = 0;
        };

        RenderTargetBackend active_startup_target() noexcept {
            const char* force_drm = std::getenv("NAO_FORCE_DRM");
            if (force_drm != nullptr && force_drm[0] != '\0' && force_drm[0] != '0') {
                return RenderTargetBackend::DrmKms;
            }
            const char* env_display = std::getenv("DISPLAY");
            if (env_display != nullptr && env_display[0] != '\0') {
                return RenderTargetBackend::X11;
            }
            return RenderTargetBackend::DrmKms;
        }

        std::string render_target_status_text(const DisplaySettingsState& state) {
            const RenderTargetBackend active = active_startup_target();
            const char* selected_name =
                (state.render_target == RenderTargetBackend::DrmKms) ? "DRM/KMS" : "X11";

            if (state.render_target == active) {
                return std::string("Active (") + selected_name + ")";
            }
            return std::string("Pending restart -> ") + selected_name;
        }

        OptionList collect_render_target_options(const DisplaySettingsState& state) {
            OptionList out;
            out.items = {"X11", "DRM/KMS"};
            out.selected_index = (state.render_target == RenderTargetBackend::DrmKms) ? 1 : 0;
            return out;
        }

        OptionList collect_resolution_options(const DisplaySettingsState& state) {
            OptionList out;
            for (const auto& m : state.available_modes) {
                const std::string label = std::to_string(m.width) + "x" + std::to_string(m.height);
                if (std::find(out.items.begin(), out.items.end(), label) == out.items.end()) {
                    if (m.width == state.width && m.height == state.height) {
                        out.selected_index = static_cast<int>(out.items.size());
                    }
                    out.items.push_back(label);
                }
            }
            if (out.items.empty()) {
                out.items.push_back(std::to_string(state.width) + "x" + std::to_string(state.height));
            }
            return out;
        }

        OptionList collect_refresh_options(const DisplaySettingsState& state) {
            OptionList out;
            for (const auto& m : state.available_modes) {
                if (m.width == state.width && m.height == state.height) {
                    const std::string label = std::to_string(m.refresh_hz) + " Hz";
                    if (std::find(out.items.begin(), out.items.end(), label) == out.items.end()) {
                        if (m.refresh_hz == state.refresh_hz) {
                            out.selected_index = static_cast<int>(out.items.size());
                        }
                        out.items.push_back(label);
                    }
                }
            }
            if (out.items.empty()) {
                out.items.push_back(std::to_string(state.refresh_hz) + " Hz");
            }
            return out;
        }

        bool apply_resolution_selection(DisplaySettingsState& state, const std::string& val) noexcept {
            const auto x_pos = val.find('x');
            if (x_pos == std::string::npos) {
                return false;
            }
            const uint32_t w = static_cast<uint32_t>(std::strtoul(val.substr(0, x_pos).c_str(), nullptr, 10));
            const uint32_t h = static_cast<uint32_t>(std::strtoul(val.substr(x_pos + 1).c_str(), nullptr, 10));
            if (w == 0 || h == 0) {
                return false;
            }

            state.width = w;
            state.height = h;

            bool hz_supported = false;
            uint32_t first_hz = state.refresh_hz;
            bool found_mode = false;
            for (const auto& m : state.available_modes) {
                if (m.width == w && m.height == h) {
                    if (!found_mode) {
                        first_hz = m.refresh_hz;
                        found_mode = true;
                    }
                    if (m.refresh_hz == state.refresh_hz) {
                        hz_supported = true;
                        break;
                    }
                }
            }
            if (!hz_supported && found_mode) {
                state.refresh_hz = first_hz;
            }
            return true;
        }
    } // namespace

    void DisplayPageBuilder::build(PageBuildContext& ctx, int& io_raw_y) const {
        DisplaySettingsState* disp = &ctx.display_state;

        const OptionList target_opts = collect_render_target_options(*disp);
        append_setting_dropdown(
            ctx,
            io_raw_y,
            "display.render_target",
            "Render Target",
            target_opts.items,
            target_opts.selected_index,
            [disp](int index, const std::string& val) {
                if (index == 1 || val == "DRM/KMS") {
                    disp->render_target = RenderTargetBackend::DrmKms;
                } else {
                    disp->render_target = RenderTargetBackend::X11;
                }
            }
        );

        append_setting_row(
            ctx,
            io_raw_y,
            "display.render_target_status",
            "Backend Status",
            render_target_status_text(*disp)
        );

        append_setting_row(ctx, io_raw_y, "display.mode", "Output Mode", "Native CRTC");
        append_setting_row(ctx, io_raw_y, "display.vsync", "Vsync / Present", "DRM Page Flip");

        const OptionList res = collect_resolution_options(*disp);
        append_setting_dropdown(
            ctx,
            io_raw_y,
            "display.resolution",
            "Resolution",
            res.items,
            res.selected_index,
            [disp](int, const std::string& val) {
                apply_resolution_selection(*disp, val);
            }
        );

        const OptionList hz = collect_refresh_options(*disp);
        append_setting_dropdown(
            ctx,
            io_raw_y,
            "display.refresh_rate",
            "Refresh Rate",
            hz.items,
            hz.selected_index,
            [disp](int, const std::string& val) {
                const uint32_t rate = static_cast<uint32_t>(std::strtoul(val.c_str(), nullptr, 10));
                if (rate > 0) {
                    disp->refresh_hz = rate;
                }
            }
        );
    }
} // namespace nao::shell