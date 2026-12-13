#pragma once

#include "interface/i_display.hpp"

#include <EGL/egl.h>
#include <X11/Xlib.h>

#include <cstdint>
#include <string>
#include <vector>

namespace nao::platform {
    class X11Display final : public nao::interface::IDisplay {
    public:
        X11Display(
            uint32_t width = 1280,
            uint32_t height = 720,
            uint32_t refresh_hz = 60,
            const std::string& title = "NaoArch-DE (X11)",
            const char* display_name = nullptr
        );
        ~X11Display() override;

        X11Display(const X11Display&) = delete;
        X11Display& operator=(const X11Display&) = delete;
        X11Display(X11Display&&) = delete;
        X11Display& operator=(X11Display&&) = delete;

        [[nodiscard]] uint32_t width() const noexcept override { return width_; }
        [[nodiscard]] uint32_t height() const noexcept override { return height_; }
        [[nodiscard]] uint32_t refresh_hz() const noexcept override { return refresh_hz_; }
        [[nodiscard]] std::vector<nao::interface::DisplayMode> available_modes() const override;
        [[nodiscard]] bool set_mode(uint32_t width, uint32_t height, uint32_t refresh_hz) override;
        void present_frame() override;

        void sync_window_size(uint32_t width, uint32_t height) noexcept;
        [[nodiscard]] bool io_error_occurred() const noexcept;

        [[nodiscard]] Display* x_display() const noexcept { return dpy_; }
        [[nodiscard]] Window x_window() const noexcept { return win_; }
        [[nodiscard]] Atom wm_delete_atom() const noexcept { return wm_delete_; }

    private:
        void init_x11_and_egl(const char* display_name, const std::string& title);
        void cleanup_egl() noexcept;
        void cleanup_x11() noexcept;

        uint32_t width_ = 1280;
        uint32_t height_ = 720;
        uint32_t refresh_hz_ = 60;

        Display* dpy_ = nullptr;
        int screen_ = 0;
        Window win_ = 0;
        Colormap cmap_ = 0;
        Atom wm_delete_ = 0;

        EGLDisplay egl_dpy_ = EGL_NO_DISPLAY;
        EGLContext egl_ctx_ = EGL_NO_CONTEXT;
        EGLSurface egl_surf_ = EGL_NO_SURFACE;
    };
} // namespace nao::platform