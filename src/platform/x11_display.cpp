#include "platform/x11_display.hpp"

#include <GLES2/gl2.h>
#include <X11/Xutil.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace nao::platform {
    namespace {
        std::atomic<bool> g_x11_io_error{false};
        std::once_flag g_handlers_installed_flag;

        int nao_x11_error_handler(Display* dpy, XErrorEvent* ev) {
            if (dpy == nullptr || ev == nullptr) {
                return 0;
            }
            char err_text[256]{};
            XGetErrorText(dpy, ev->error_code, err_text, sizeof(err_text));
            std::fprintf(
                stderr,
                "[x11] protocol error: %s (code=%u, req=%u, minor=%u, resource=0x%lx)\n",
                err_text,
                static_cast<unsigned>(ev->error_code),
                static_cast<unsigned>(ev->request_code),
                static_cast<unsigned>(ev->minor_code),
                static_cast<unsigned long>(ev->resourceid)
            );
            std::fflush(stderr);
            return 0;
        }

        int nao_x11_io_error_handler(Display* /*dpy*/) {
            g_x11_io_error.store(true, std::memory_order_release);
            std::fprintf(stderr, "[x11] fatal I/O error (X server connection lost)\n");
            std::fflush(stderr);
            return 0;
        }

        void ensure_x11_error_handlers_installed() noexcept {
            std::call_once(g_handlers_installed_flag, []() {
                XSetErrorHandler(&nao_x11_error_handler);
                XSetIOErrorHandler(&nao_x11_io_error_handler);
            });
        }
    } // namespace

    X11Display::X11Display(
        uint32_t width,
        uint32_t height,
        uint32_t refresh_hz,
        const std::string& title,
        const char* display_name
    )
        : width_(width == 0 ? 1280 : width),
          height_(height == 0 ? 720 : height),
          refresh_hz_(refresh_hz == 0 ? 60 : refresh_hz) {
        ensure_x11_error_handlers_installed();
        g_x11_io_error.store(false, std::memory_order_release);

        try {
            init_x11_and_egl(display_name, title);
        } catch (...) {
            cleanup_egl();
            cleanup_x11();
            throw;
        }
    }

    X11Display::~X11Display() {
        cleanup_egl();
        cleanup_x11();
    }

    bool X11Display::io_error_occurred() const noexcept {
        return g_x11_io_error.load(std::memory_order_acquire);
    }

    void X11Display::init_x11_and_egl(const char* display_name, const std::string& title) {
        dpy_ = XOpenDisplay(display_name);
        if (dpy_ == nullptr) {
            throw std::runtime_error("X11Display: XOpenDisplay failed");
        }

        screen_ = DefaultScreen(dpy_);
        Window root = RootWindow(dpy_, screen_);
        XSelectInput(dpy_, root, SubstructureNotifyMask);

        egl_dpy_ = eglGetDisplay(reinterpret_cast<EGLNativeDisplayType>(dpy_));
        if (egl_dpy_ == EGL_NO_DISPLAY) {
            throw std::runtime_error("X11Display: eglGetDisplay failed");
        }

        EGLint major = 0;
        EGLint minor = 0;
        if (!eglInitialize(egl_dpy_, &major, &minor)) {
            throw std::runtime_error("X11Display: eglInitialize failed");
        }

        if (!eglBindAPI(EGL_OPENGL_ES_API)) {
            throw std::runtime_error("X11Display: eglBindAPI(EGL_OPENGL_ES_API) failed");
        }

        const EGLint cfg_attribs[] = {
            EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
            EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
            EGL_RED_SIZE, 8,
            EGL_GREEN_SIZE, 8,
            EGL_BLUE_SIZE, 8,
            EGL_ALPHA_SIZE, 8,
            EGL_DEPTH_SIZE, 16,
            EGL_NONE
        };

        EGLConfig egl_cfg = nullptr;
        EGLint num_configs = 0;
        if (!eglChooseConfig(egl_dpy_, cfg_attribs, &egl_cfg, 1, &num_configs) || num_configs < 1) {
            throw std::runtime_error("X11Display: eglChooseConfig failed for GLES2");
        }

        EGLint native_visual_id = 0;
        if (!eglGetConfigAttrib(egl_dpy_, egl_cfg, EGL_NATIVE_VISUAL_ID, &native_visual_id)) {
            throw std::runtime_error("X11Display: eglGetConfigAttrib(EGL_NATIVE_VISUAL_ID) failed");
        }

        XVisualInfo vis_template{};
        vis_template.visualid = static_cast<VisualID>(native_visual_id);
        int vis_count = 0;
        XVisualInfo* vis_info = XGetVisualInfo(dpy_, VisualIDMask, &vis_template, &vis_count);
        if (vis_info == nullptr || vis_count < 1) {
            if (vis_info != nullptr) {
                XFree(vis_info);
            }
            throw std::runtime_error("X11Display: XGetVisualInfo failed for EGL visual");
        }

        cmap_ = XCreateColormap(dpy_, root, vis_info->visual, AllocNone);

        XSetWindowAttributes swa{};
        swa.colormap = cmap_;
        swa.background_pixel = 0;
        swa.border_pixel = 0;
        swa.event_mask = ExposureMask |
                         StructureNotifyMask |
                         PointerMotionMask |
                         ButtonPressMask |
                         ButtonReleaseMask |
                         KeyPressMask |
                         KeyReleaseMask;

        win_ = XCreateWindow(
            dpy_,
            root,
            0,
            0,
            width_,
            height_,
            0,
            vis_info->depth,
            InputOutput,
            vis_info->visual,
            CWColormap | CWBackPixel | CWBorderPixel | CWEventMask,
            &swa
        );

        XFree(vis_info);

        if (win_ == 0) {
            throw std::runtime_error("X11Display: XCreateWindow failed");
        }

        XStoreName(dpy_, win_, title.c_str());

        wm_delete_ = XInternAtom(dpy_, "WM_DELETE_WINDOW", False);
        if (wm_delete_ != None) {
            XSetWMProtocols(dpy_, win_, &wm_delete_, 1);
        }

        XMapWindow(dpy_, win_);
        XFlush(dpy_);

        egl_surf_ = eglCreateWindowSurface(
            egl_dpy_,
            egl_cfg,
            reinterpret_cast<EGLNativeWindowType>(win_),
            nullptr
        );
        if (egl_surf_ == EGL_NO_SURFACE) {
            throw std::runtime_error("X11Display: eglCreateWindowSurface failed");
        }

        const EGLint ctx_attribs[] = {
            EGL_CONTEXT_CLIENT_VERSION, 2,
            EGL_NONE
        };
        egl_ctx_ = eglCreateContext(egl_dpy_, egl_cfg, EGL_NO_CONTEXT, ctx_attribs);
        if (egl_ctx_ == EGL_NO_CONTEXT) {
            throw std::runtime_error("X11Display: eglCreateContext failed for GLES2");
        }

        if (!eglMakeCurrent(egl_dpy_, egl_surf_, egl_surf_, egl_ctx_)) {
            throw std::runtime_error("X11Display: eglMakeCurrent failed");
        }

        glViewport(0, 0, static_cast<GLsizei>(width_), static_cast<GLsizei>(height_));
    }

    void X11Display::cleanup_egl() noexcept {
        const bool server_alive = !io_error_occurred();

        if (egl_dpy_ != EGL_NO_DISPLAY) {
            eglMakeCurrent(egl_dpy_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            if (egl_surf_ != EGL_NO_SURFACE) {
                eglDestroySurface(egl_dpy_, egl_surf_);
                egl_surf_ = EGL_NO_SURFACE;
            }
            if (egl_ctx_ != EGL_NO_CONTEXT) {
                eglDestroyContext(egl_dpy_, egl_ctx_);
                egl_ctx_ = EGL_NO_CONTEXT;
            }
            if (server_alive) {
                eglTerminate(egl_dpy_);
            }
            egl_dpy_ = EGL_NO_DISPLAY;
        }
    }

    void X11Display::cleanup_x11() noexcept {
        if (dpy_ == nullptr) {
            win_ = 0;
            cmap_ = 0;
            return;
        }

        if (!io_error_occurred()) {
            if (win_ != 0) {
                XUnmapWindow(dpy_, win_);
                XDestroyWindow(dpy_, win_);
            }
            if (cmap_ != 0) {
                XFreeColormap(dpy_, cmap_);
            }
            XSync(dpy_, False);
            XCloseDisplay(dpy_);
        }

        win_ = 0;
        cmap_ = 0;
        dpy_ = nullptr;
    }

    std::vector<nao::interface::DisplayMode> X11Display::available_modes() const {
        std::vector<nao::interface::DisplayMode> modes{
            {1280, 720, 60},
            {1600, 900, 60},
            {1920, 1080, 60},
            {width_, height_, refresh_hz_}
        };

        std::vector<nao::interface::DisplayMode> unique_modes;
        for (const auto& m : modes) {
            if (m.width == 0 || m.height == 0) {
                continue;
            }
            const bool exists = std::any_of(
                unique_modes.begin(),
                unique_modes.end(),
                [&](const nao::interface::DisplayMode& cur) {
                    return cur.width == m.width &&
                           cur.height == m.height &&
                           cur.refresh_hz == m.refresh_hz;
                }
            );
            if (!exists) {
                unique_modes.push_back(m);
            }
        }
        return unique_modes;
    }

    bool X11Display::set_mode(uint32_t width, uint32_t height, uint32_t refresh_hz) {
        if (dpy_ == nullptr || win_ == 0 || width == 0 || height == 0) {
            return false;
        }
        XResizeWindow(dpy_, win_, width, height);
        XFlush(dpy_);

        width_ = width;
        height_ = height;
        if (refresh_hz > 0) {
            refresh_hz_ = refresh_hz;
        }
        if (egl_dpy_ != EGL_NO_DISPLAY && egl_ctx_ != EGL_NO_CONTEXT && egl_surf_ != EGL_NO_SURFACE) {
            glViewport(0, 0, static_cast<GLsizei>(width_), static_cast<GLsizei>(height_));
        }
        return true;
    }

    void X11Display::sync_window_size(uint32_t width, uint32_t height) noexcept {
        if (width == 0 || height == 0) {
            return;
        }
        width_ = width;
        height_ = height;
        if (egl_dpy_ != EGL_NO_DISPLAY && egl_ctx_ != EGL_NO_CONTEXT && egl_surf_ != EGL_NO_SURFACE) {
            glViewport(0, 0, static_cast<GLsizei>(width_), static_cast<GLsizei>(height_));
        }
    }

    void X11Display::present_frame() {
        if (dpy_ == nullptr || egl_dpy_ == EGL_NO_DISPLAY || egl_surf_ == EGL_NO_SURFACE) {
            return;
        }
        if (!eglSwapBuffers(egl_dpy_, egl_surf_)) {
            std::fprintf(stderr, "[x11] eglSwapBuffers failed\n");
            std::fflush(stderr);
        }
        XFlush(dpy_);
    }
} // namespace nao::platform