#pragma once

#include "interface/i_display.hpp"
#include "platform/gbm_egl_context.hpp"

#include <gbm.h>
#include <xf86drm.h>
#include <xf86drmMode.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nao::platform {
    class DrmDisplay final : public nao::interface::IDisplay {
    public:
        explicit DrmDisplay(std::string card_path = "/dev/dri/card1");
        ~DrmDisplay() override;

        DrmDisplay(const DrmDisplay&) = delete;
        DrmDisplay& operator=(const DrmDisplay&) = delete;
        DrmDisplay(DrmDisplay&&) = delete;
        DrmDisplay& operator=(DrmDisplay&&) = delete;

        [[nodiscard]] uint32_t width() const noexcept override;
        [[nodiscard]] uint32_t height() const noexcept override;
        [[nodiscard]] uint32_t refresh_hz() const noexcept override;
        [[nodiscard]] std::vector<nao::interface::DisplayMode> available_modes() const override;
        [[nodiscard]] bool set_mode(uint32_t width, uint32_t height, uint32_t refresh_hz) override;
        void present_frame() override;

    private:
        void init_drm();
        void release_front_fb() noexcept;
        void cleanup_drm() noexcept;

        std::string card_path_;
        int drm_fd_ = -1;
        uint32_t connector_id_ = 0;
        uint32_t crtc_id_ = 0;
        drmModeModeInfo mode_{};
        drmModeCrtc* saved_crtc_ = nullptr;  // console state, restored on exit
        std::vector<drmModeModeInfo> connector_modes_;

        uint32_t current_fb_id_ = 0;
        gbm_bo* current_bo_ = nullptr;

        std::unique_ptr<GbmEglContext> gl_ctx_;
    };
} // namespace nao::platform