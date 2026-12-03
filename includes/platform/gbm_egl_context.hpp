#pragma once

#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <gbm.h>

#include <cstdint>

namespace nao::platform {
    class GbmEglContext final {
    public:
        GbmEglContext(int drm_fd, uint32_t width, uint32_t height);
        ~GbmEglContext();

        GbmEglContext(const GbmEglContext&) = delete;
        GbmEglContext& operator=(const GbmEglContext&) = delete;
        GbmEglContext(GbmEglContext&&) = delete;
        GbmEglContext& operator=(GbmEglContext&&) = delete;

        void recreate_surface(uint32_t width, uint32_t height);
        [[nodiscard]] bool swap_and_lock_front_buffer(gbm_bo*& out_bo) noexcept;
        void release_buffer(gbm_bo* bo) noexcept;

        [[nodiscard]] gbm_device* device() const noexcept { return gbm_device_; }
        [[nodiscard]] gbm_surface* surface() const noexcept { return gbm_surface_; }

    private:
        void init_gbm(uint32_t width, uint32_t height);
        void init_egl();
        void create_surface(uint32_t width, uint32_t height);
        void destroy_surface() noexcept;
        void cleanup() noexcept;

        int drm_fd_ = -1;
        gbm_device* gbm_device_ = nullptr;
        gbm_surface* gbm_surface_ = nullptr;

        EGLDisplay egl_display_ = EGL_NO_DISPLAY;
        EGLContext egl_context_ = EGL_NO_CONTEXT;
        EGLSurface egl_surface_ = EGL_NO_SURFACE;
        EGLConfig egl_config_{};
    };
} // namespace nao::platform