#include "platform/gbm_egl_context.hpp"

#include <stdexcept>
#include <string>
#include <vector>

namespace nao::platform {
    GbmEglContext::GbmEglContext(int drm_fd, uint32_t width, uint32_t height)
        : drm_fd_(drm_fd) {
        if (drm_fd_ < 0) {
            throw std::runtime_error("GbmEglContext: invalid DRM file descriptor");
        }
        try {
            init_gbm(width, height);
            init_egl();
            create_surface(width, height);
        } catch (...) {
            cleanup();
            throw;
        }
    }

    GbmEglContext::~GbmEglContext() {
        cleanup();
    }

    void GbmEglContext::init_gbm(uint32_t width, uint32_t height) {
        (void)width;
        (void)height;
        gbm_device_ = gbm_create_device(drm_fd_);
        if (!gbm_device_) {
            throw std::runtime_error("GbmEglContext: gbm_create_device failed");
        }
    }

    void GbmEglContext::init_egl() {
        egl_display_ = eglGetDisplay(reinterpret_cast<EGLNativeDisplayType>(gbm_device_));
        if (egl_display_ == EGL_NO_DISPLAY) {
            throw std::runtime_error("GbmEglContext: eglGetDisplay failed");
        }

        EGLint major = 0;
        EGLint minor = 0;
        if (!eglInitialize(egl_display_, &major, &minor)) {
            throw std::runtime_error("GbmEglContext: eglInitialize failed");
        }

        if (!eglBindAPI(EGL_OPENGL_ES_API)) {
            throw std::runtime_error("GbmEglContext: eglBindAPI(EGL_OPENGL_ES_API) failed");
        }

        const EGLint config_attribs[] = {
            EGL_RED_SIZE, 8,
            EGL_GREEN_SIZE, 8,
            EGL_BLUE_SIZE, 8,
            EGL_ALPHA_SIZE, 0,
            EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
            EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
            EGL_NONE
        };

        EGLint num_configs = 0;
        if (!eglChooseConfig(egl_display_, config_attribs, nullptr, 0, &num_configs) || num_configs < 1) {
            throw std::runtime_error(
                "GbmEglContext: eglChooseConfig count failed (eglError=0x" +
                std::to_string(eglGetError()) + ")"
            );
        }

        std::vector<EGLConfig> configs(static_cast<size_t>(num_configs));
        if (!eglChooseConfig(egl_display_, config_attribs, configs.data(), num_configs, &num_configs) || num_configs < 1) {
            throw std::runtime_error(
                "GbmEglContext: eglChooseConfig query failed (eglError=0x" +
                std::to_string(eglGetError()) + ")"
            );
        }

        EGLConfig chosen = configs[0];
        for (EGLint i = 0; i < num_configs; ++i) {
            EGLint native_visual_id = 0;
            if (eglGetConfigAttrib(egl_display_, configs[i], EGL_NATIVE_VISUAL_ID, &native_visual_id) &&
                static_cast<uint32_t>(native_visual_id) == GBM_FORMAT_XRGB8888) {
                chosen = configs[i];
                break;
            }
        }
        egl_config_ = chosen;

        const EGLint context_attribs[] = {
            EGL_CONTEXT_CLIENT_VERSION, 2,
            EGL_NONE
        };

        egl_context_ = eglCreateContext(egl_display_, egl_config_, EGL_NO_CONTEXT, context_attribs);
        if (egl_context_ == EGL_NO_CONTEXT) {
            throw std::runtime_error("GbmEglContext: eglCreateContext failed");
        }
    }

    void GbmEglContext::create_surface(uint32_t width, uint32_t height) {
        gbm_surface_ = gbm_surface_create(
            gbm_device_,
            width,
            height,
            GBM_FORMAT_XRGB8888,
            GBM_BO_USE_SCANOUT | GBM_BO_USE_RENDERING
        );
        if (!gbm_surface_) {
            throw std::runtime_error("GbmEglContext: gbm_surface_create failed");
        }

        egl_surface_ = eglCreateWindowSurface(
            egl_display_,
            egl_config_,
            reinterpret_cast<EGLNativeWindowType>(gbm_surface_),
            nullptr
        );
        if (egl_surface_ == EGL_NO_SURFACE) {
            throw std::runtime_error(
                "GbmEglContext: eglCreateWindowSurface failed (eglError=0x" +
                std::to_string(eglGetError()) + ")"
            );
        }

        if (!eglMakeCurrent(egl_display_, egl_surface_, egl_surface_, egl_context_)) {
            throw std::runtime_error("GbmEglContext: eglMakeCurrent failed");
        }

        glViewport(0, 0, static_cast<GLsizei>(width), static_cast<GLsizei>(height));
    }

    void GbmEglContext::destroy_surface() noexcept {
        if (egl_display_ != EGL_NO_DISPLAY && egl_surface_ != EGL_NO_SURFACE) {
            eglMakeCurrent(egl_display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            eglDestroySurface(egl_display_, egl_surface_);
            egl_surface_ = EGL_NO_SURFACE;
        }
        if (gbm_surface_) {
            gbm_surface_destroy(gbm_surface_);
            gbm_surface_ = nullptr;
        }
    }

    void GbmEglContext::recreate_surface(uint32_t width, uint32_t height) {
        destroy_surface();
        create_surface(width, height);
    }

    bool GbmEglContext::swap_and_lock_front_buffer(gbm_bo*& out_bo) noexcept {
        out_bo = nullptr;
        if (egl_display_ == EGL_NO_DISPLAY || egl_surface_ == EGL_NO_SURFACE || !gbm_surface_) {
            return false;
        }
        if (!eglSwapBuffers(egl_display_, egl_surface_)) {
            return false;
        }
        gbm_bo* bo = gbm_surface_lock_front_buffer(gbm_surface_);
        if (!bo) {
            return false;
        }
        out_bo = bo;
        return true;
    }

    void GbmEglContext::release_buffer(gbm_bo* bo) noexcept {
        if (bo && gbm_surface_) {
            gbm_surface_release_buffer(gbm_surface_, bo);
        }
    }

    void GbmEglContext::cleanup() noexcept {
        destroy_surface();

        if (egl_display_ != EGL_NO_DISPLAY) {
            if (egl_context_ != EGL_NO_CONTEXT) {
                eglDestroyContext(egl_display_, egl_context_);
                egl_context_ = EGL_NO_CONTEXT;
            }
            eglTerminate(egl_display_);
            egl_display_ = EGL_NO_DISPLAY;
        }

        if (gbm_device_) {
            gbm_device_destroy(gbm_device_);
            gbm_device_ = nullptr;
        }
    }
} // namespace nao::platform