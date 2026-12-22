#pragma once

#include "model/shell_layout.hpp"
#include "../shared/transparency.hpp"
#include "shell/bottom_bar/bottom_bar_config_loader.hpp"
#include "shell/bottom_bar/bottom_bar_painter.hpp"

#include <GLES2/gl2.h>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nao::shell {
    struct BottomBarClickAction {
        bool restored_existing = false;
        std::string restored_window_id;
        std::string launch_command;
    };

    class BottomBar final : public ITransparencyConfigurable {
    public:
        using WindowRestoreResolver = std::function<std::string(const nao::model::AppSlot& slot)>;
        using WindowRestoreExecutor = std::function<bool(const std::string& window_id)>;
        using LaunchCommandExecutor = std::function<void(const std::string& cmd)>;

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
        void set_config(const BottomBarConfig& config) noexcept;
        [[nodiscard]] const BottomBarConfig& config() const noexcept { return config_; }

        void set_transparency(int transparency_percent) noexcept override;
        [[nodiscard]] int transparency() const noexcept override { return config_.transparency; }

        void set_hovered_slot(std::string slot_id);
        [[nodiscard]] const std::string& hovered_slot() const noexcept { return hovered_slot_id_; }

        void set_window_restore_resolver(WindowRestoreResolver resolver) {
            restore_resolver_ = std::move(resolver);
        }
        void set_window_restore_executor(WindowRestoreExecutor executor) {
            restore_executor_ = std::move(executor);
        }
        void set_launch_command_executor(LaunchCommandExecutor executor) {
            launch_executor_ = std::move(executor);
        }

        void set_apps(const std::vector<nao::model::AppConfigItem>& apps);

        BottomBarClickAction handle_slot_click(
            const std::vector<nao::model::AppSlot>& app_slots,
            double px,
            double py
        );

        void draw(
            const nao::model::Rect& bottom_bar,
            const std::vector<nao::model::AppSlot>& app_slots
        ) const;

    private:
        void load_icons(const std::vector<nao::model::AppConfigItem>& apps);
        void draw_circle_slot(const nao::model::Rect& rect, const RgbaColor& bg, bool hovered) const;
        void draw_box_slot(const nao::model::Rect& rect, const RgbaColor& bg, bool hovered) const;
        void draw_slot(const nao::model::AppSlot& slot, GLuint icon_tex) const;
        void cleanup_textures() noexcept;

        int screen_w_ = 0;
        int screen_h_ = 0;
        BottomBarConfig config_;
        std::string hovered_slot_id_;

        std::unique_ptr<BottomBarPainter> painter_;
        std::vector<GLuint> icon_textures_;

        WindowRestoreResolver restore_resolver_{};
        WindowRestoreExecutor restore_executor_{};
        LaunchCommandExecutor launch_executor_{};
    };
} // namespace nao::shell