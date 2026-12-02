#pragma once

#include "interface/i_display.hpp"
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <gbm.h>
#include <xf86drm.h>
#include <xf86drmMode.h>

#include <cstdint>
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
        bool set_mode(uint32_t width, uint32_t height, uint32_t refresh_hz) override;
        void present_frame() override;

    private:
        void init_drm();
        void init_gbm_and_egl();
        void recreate_surface_for_mode();
        void cleanup_egl();
        void cleanup_gbm();
        void cleanup_drm();

        std::string card_path_;
        int drm_fd_ = -1;
        uint32_t connector_id_ = 0;
        uint32_t crtc_id_ = 0;
        drmModeModeInfo mode_{};
        std::vector<drmModeModeInfo> connector_modes_;

        uint32_t current_fb_id_ = 0;
        gbm_bo* current_bo_ = nullptr;

        gbm_device* gbm_device_ = nullptr;
        gbm_surface* gbm_surface_ = nullptr;

        EGLDisplay egl_display_ = EGL_NO_DISPLAY;
        EGLContext egl_context_ = EGL_NO_CONTEXT;
        EGLSurface egl_surface_ = EGL_NO_SURFACE;
        EGLConfig egl_config_{};
    };
} // namespace nao::platform