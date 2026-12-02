#include "platform/display.hpp"

#include <fcntl.h>
#include <unistd.h>

#include <array>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace nao::platform {
    namespace {
        uint32_t mode_refresh_hz(const drmModeModeInfo& m) noexcept {
            if (m.vrefresh > 0) {
                return m.vrefresh;
            }
            if (m.htotal > 0 && m.vtotal > 0) {
                const uint64_t num = static_cast<uint64_t>(m.clock) * 1000ULL;
                const uint64_t den = static_cast<uint64_t>(m.htotal) * static_cast<uint64_t>(m.vtotal);
                return static_cast<uint32_t>((num + den / 2ULL) / den);
            }
            return 60;
        }
    } // namespace

    DrmDisplay::DrmDisplay(std::string card_path)
        : card_path_(std::move(card_path)) {
        try {
            init_drm();
            init_gbm_and_egl();
        } catch (...) {
            cleanup_egl();
            cleanup_gbm();
            cleanup_drm();
            throw;
        }
    }

    DrmDisplay::~DrmDisplay() {
        cleanup_egl();
        cleanup_gbm();
        cleanup_drm();
    }

    void DrmDisplay::init_drm() {
        const std::array<std::string, 8> candidates = {
            card_path_,
            "/dev/dri/card1",
            "/dev/dri/card0",
            "/dev/dri/card2",
            "/dev/dri/card3",
            "/dev/dri/card4",
            "/dev/dri/card5",
            "/dev/dri/card6"
        };

        bool found = false;

        for (const auto& path : candidates) {
            if (path.empty()) {
                continue;
            }

            cleanup_drm();
            drm_fd_ = open(path.c_str(), O_RDWR | O_CLOEXEC);
            if (drm_fd_ < 0) {
                continue;
            }

            drmModeRes* resources = drmModeGetResources(drm_fd_);
            if (!resources) {
                continue;
            }

            drmModeConnector* connected = nullptr;
            for (int i = 0; i < resources->count_connectors; ++i) {
                drmModeConnector* candidate = drmModeGetConnector(drm_fd_, resources->connectors[i]);
                if (!candidate) {
                    continue;
                }
                if (candidate->connection == DRM_MODE_CONNECTED && candidate->count_modes > 0) {
                    connected = candidate;
                    break;
                }
                drmModeFreeConnector(candidate);
            }

            if (!connected) {
                drmModeFreeResources(resources);
                continue;
            }

            card_path_ = path;
            connector_id_ = connected->connector_id;
            mode_ = connected->modes[0];
            crtc_id_ = 0;

            connector_modes_.clear();
            connector_modes_.reserve(static_cast<size_t>(connected->count_modes));
            for (int m = 0; m < connected->count_modes; ++m) {
                connector_modes_.push_back(connected->modes[m]);
            }

            if (connected->encoder_id != 0) {
                drmModeEncoder* encoder = drmModeGetEncoder(drm_fd_, connected->encoder_id);
                if (encoder) {
                    if (encoder->crtc_id != 0) {
                        crtc_id_ = encoder->crtc_id;
                    }
                    drmModeFreeEncoder(encoder);
                }
            }

            if (crtc_id_ == 0 && resources->count_crtcs > 0) {
                for (int e = 0; e < connected->count_encoders && crtc_id_ == 0; ++e) {
                    drmModeEncoder* encoder = drmModeGetEncoder(drm_fd_, connected->encoders[e]);
                    if (!encoder) {
                        continue;
                    }
                    for (int c = 0; c < resources->count_crtcs; ++c) {
                        if ((encoder->possible_crtcs & (1u << c)) != 0) {
                            crtc_id_ = resources->crtcs[c];
                            break;
                        }
                    }
                    drmModeFreeEncoder(encoder);
                }
            }

            drmModeFreeConnector(connected);
            drmModeFreeResources(resources);

            if (crtc_id_ != 0) {
                found = true;
                break;
            }
        }

        if (!found) {
            cleanup_drm();
            throw std::runtime_error("DrmDisplay: no connected DRM display with modes found");
        }
    }

    void DrmDisplay::init_gbm_and_egl() {
        gbm_device_ = gbm_create_device(drm_fd_);
        if (!gbm_device_) {
            throw std::runtime_error("DrmDisplay: gbm_create_device failed");
        }

        gbm_surface_ = gbm_surface_create(
            gbm_device_,
            mode_.hdisplay,
            mode_.vdisplay,
            GBM_FORMAT_XRGB8888,
            GBM_BO_USE_SCANOUT | GBM_BO_USE_RENDERING
        );
        if (!gbm_surface_) {
            throw std::runtime_error("DrmDisplay: gbm_surface_create failed");
        }

        egl_display_ = eglGetDisplay(reinterpret_cast<EGLNativeDisplayType>(gbm_device_));
        if (egl_display_ == EGL_NO_DISPLAY) {
            throw std::runtime_error("DrmDisplay: eglGetDisplay failed");
        }

        EGLint major = 0;
        EGLint minor = 0;
        if (!eglInitialize(egl_display_, &major, &minor)) {
            throw std::runtime_error("DrmDisplay: eglInitialize failed");
        }

        if (!eglBindAPI(EGL_OPENGL_ES_API)) {
            throw std::runtime_error("DrmDisplay: eglBindAPI(EGL_OPENGL_ES_API) failed");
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
                "DrmDisplay: eglChooseConfig count failed (eglError=0x" +
                std::to_string(eglGetError()) + ")"
            );
        }

        std::vector<EGLConfig> configs(static_cast<size_t>(num_configs));
        if (!eglChooseConfig(egl_display_, config_attribs, configs.data(), num_configs, &num_configs) || num_configs < 1) {
            throw std::runtime_error(
                "DrmDisplay: eglChooseConfig query failed (eglError=0x" +
                std::to_string(eglGetError()) + ")"
            );
        }

        EGLConfig config = configs[0];
        for (EGLint i = 0; i < num_configs; ++i) {
            EGLint native_visual_id = 0;
            if (eglGetConfigAttrib(egl_display_, configs[i], EGL_NATIVE_VISUAL_ID, &native_visual_id) &&
                static_cast<uint32_t>(native_visual_id) == GBM_FORMAT_XRGB8888) {
                config = configs[i];
                break;
            }
        }
        egl_config_ = config;

        const EGLint context_attribs[] = {
            EGL_CONTEXT_CLIENT_VERSION, 2,
            EGL_NONE
        };

        egl_context_ = eglCreateContext(egl_display_, config, EGL_NO_CONTEXT, context_attribs);
        if (egl_context_ == EGL_NO_CONTEXT) {
            throw std::runtime_error("DrmDisplay: eglCreateContext failed");
        }

        egl_surface_ = eglCreateWindowSurface(
            egl_display_,
            config,
            reinterpret_cast<EGLNativeWindowType>(gbm_surface_),
            nullptr
        );
        if (egl_surface_ == EGL_NO_SURFACE) {
            throw std::runtime_error(
                "DrmDisplay: eglCreateWindowSurface failed (eglError=0x" +
                std::to_string(eglGetError()) + ")"
            );
        }

        if (!eglMakeCurrent(egl_display_, egl_surface_, egl_surface_, egl_context_)) {
            throw std::runtime_error("DrmDisplay: eglMakeCurrent failed");
        }

        glViewport(0, 0, static_cast<GLsizei>(mode_.hdisplay), static_cast<GLsizei>(mode_.vdisplay));
    }

    void DrmDisplay::recreate_surface_for_mode() {
        if (egl_display_ != EGL_NO_DISPLAY && egl_surface_ != EGL_NO_SURFACE) {
            eglMakeCurrent(egl_display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            eglDestroySurface(egl_display_, egl_surface_);
            egl_surface_ = EGL_NO_SURFACE;
        }

        if (current_fb_id_ != 0 && drm_fd_ >= 0) {
            drmModeRmFB(drm_fd_, current_fb_id_);
            current_fb_id_ = 0;
        }
        if (current_bo_ && gbm_surface_) {
            gbm_surface_release_buffer(gbm_surface_, current_bo_);
            current_bo_ = nullptr;
        }
        if (gbm_surface_) {
            gbm_surface_destroy(gbm_surface_);
            gbm_surface_ = nullptr;
        }

        gbm_surface_ = gbm_surface_create(
            gbm_device_,
            mode_.hdisplay,
            mode_.vdisplay,
            GBM_FORMAT_XRGB8888,
            GBM_BO_USE_SCANOUT | GBM_BO_USE_RENDERING
        );
        if (!gbm_surface_) {
            throw std::runtime_error("DrmDisplay: gbm_surface_create failed on mode change");
        }

        egl_surface_ = eglCreateWindowSurface(
            egl_display_,
            egl_config_,
            reinterpret_cast<EGLNativeWindowType>(gbm_surface_),
            nullptr
        );
        if (egl_surface_ == EGL_NO_SURFACE) {
            throw std::runtime_error("DrmDisplay: eglCreateWindowSurface failed on mode change");
        }

        if (!eglMakeCurrent(egl_display_, egl_surface_, egl_surface_, egl_context_)) {
            throw std::runtime_error("DrmDisplay: eglMakeCurrent failed on mode change");
        }

        glViewport(0, 0, static_cast<GLsizei>(mode_.hdisplay), static_cast<GLsizei>(mode_.vdisplay));
    }

    uint32_t DrmDisplay::width() const noexcept {
        return mode_.hdisplay;
    }

    uint32_t DrmDisplay::height() const noexcept {
        return mode_.vdisplay;
    }

    uint32_t DrmDisplay::refresh_hz() const noexcept {
        return mode_refresh_hz(mode_);
    }

    std::vector<nao::interface::DisplayMode> DrmDisplay::available_modes() const {
        std::vector<nao::interface::DisplayMode> out;
        out.reserve(connector_modes_.size());
        for (const auto& m : connector_modes_) {
            out.push_back(nao::interface::DisplayMode{
                m.hdisplay,
                m.vdisplay,
                mode_refresh_hz(m)
            });
        }
        return out;
    }

    bool DrmDisplay::set_mode(uint32_t width, uint32_t height, uint32_t refresh_hz) {
        const drmModeModeInfo* best = nullptr;
        for (const auto& m : connector_modes_) {
            if (m.hdisplay == width && m.vdisplay == height) {
                if (!best) {
                    best = &m;
                }
                if (mode_refresh_hz(m) == refresh_hz) {
                    best = &m;
                    break;
                }
            }
        }

        if (!best) {
            return false;
        }

        mode_ = *best;
        recreate_surface_for_mode();
        return true;
    }

    void DrmDisplay::present_frame() {
        if (egl_display_ == EGL_NO_DISPLAY || egl_surface_ == EGL_NO_SURFACE || !gbm_surface_) {
            return;
        }

        if (!eglSwapBuffers(egl_display_, egl_surface_)) {
            return;
        }

        gbm_bo* bo = gbm_surface_lock_front_buffer(gbm_surface_);
        if (!bo) {
            return;
        }

        uint32_t fb_id = 0;
        const uint32_t handle = gbm_bo_get_handle(bo).u32;
        const uint32_t stride = gbm_bo_get_stride(bo);

        if (drmModeAddFB(drm_fd_, mode_.hdisplay, mode_.vdisplay, 24, 32, stride, handle, &fb_id) == 0) {
            if (drmModeSetCrtc(drm_fd_, crtc_id_, fb_id, 0, 0, &connector_id_, 1, &mode_) == 0) {
                if (current_fb_id_ != 0 && drm_fd_ >= 0) {
                    drmModeRmFB(drm_fd_, current_fb_id_);
                }
                if (current_bo_ && gbm_surface_) {
                    gbm_surface_release_buffer(gbm_surface_, current_bo_);
                }
                current_fb_id_ = fb_id;
                current_bo_ = bo;
                return;
            }
            drmModeRmFB(drm_fd_, fb_id);
        }

        gbm_surface_release_buffer(gbm_surface_, bo);
    }

    void DrmDisplay::cleanup_egl() {
        if (egl_display_ != EGL_NO_DISPLAY) {
            eglMakeCurrent(egl_display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            if (egl_context_ != EGL_NO_CONTEXT) {
                eglDestroyContext(egl_display_, egl_context_);
                egl_context_ = EGL_NO_CONTEXT;
            }
            if (egl_surface_ != EGL_NO_SURFACE) {
                eglDestroySurface(egl_display_, egl_surface_);
                egl_surface_ = EGL_NO_SURFACE;
            }
            eglTerminate(egl_display_);
            egl_display_ = EGL_NO_DISPLAY;
        }
    }

    void DrmDisplay::cleanup_gbm() {
        if (current_bo_ && gbm_surface_) {
            gbm_surface_release_buffer(gbm_surface_, current_bo_);
            current_bo_ = nullptr;
        }
        if (gbm_surface_) {
            gbm_surface_destroy(gbm_surface_);
            gbm_surface_ = nullptr;
        }
        if (gbm_device_) {
            gbm_device_destroy(gbm_device_);
            gbm_device_ = nullptr;
        }
    }

    void DrmDisplay::cleanup_drm() {
        if (current_fb_id_ != 0 && drm_fd_ >= 0) {
            drmModeRmFB(drm_fd_, current_fb_id_);
            current_fb_id_ = 0;
        }
        if (drm_fd_ >= 0) {
            close(drm_fd_);
            drm_fd_ = -1;
        }
    }
} // namespace nao::platform