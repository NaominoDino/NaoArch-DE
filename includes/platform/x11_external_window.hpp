#pragma once

#include "compositor/views/settings_window_shader.hpp"
#include "compositor/window.hpp"
#include "render/font_atlas.hpp"

#include <X11/Xlib.h>
#include <memory>
#include <string>

namespace nao::shell {
    class X11ExternalWindow final : public Window {
    public:
        X11ExternalWindow(
            std::string id,
            std::string title,
            nao::model::Rect bounds,
            ::Display* dpy,
            ::Window client_win,
            std::shared_ptr<nao::render::FontAtlas> font_atlas
        );
        ~X11ExternalWindow() noexcept override;

        X11ExternalWindow(const X11ExternalWindow&) = delete;
        X11ExternalWindow& operator=(const X11ExternalWindow&) = delete;

        X11ExternalWindow(X11ExternalWindow&&) = delete;
        X11ExternalWindow& operator=(X11ExternalWindow&&) = delete;

        ::Window client_window() const noexcept { return client_win_; }
        void focus_client() const noexcept;

        void set_bounds(const nao::model::Rect& bounds) noexcept override;
        void set_visible(bool visible) noexcept override;
        void minimize() noexcept override;
        void toggle_fullscreen(const nao::model::Rect& screen_bounds) noexcept;
        void close() noexcept override;
        void draw(int screen_w, int screen_h) const override;

    private:
        void sync_client_geometry(bool force_sync = false) const noexcept;
        void send_wm_delete_or_kill() const noexcept;

        ::Display* dpy_ = nullptr;
        ::Window client_win_ = 0;
        std::shared_ptr<nao::render::FontAtlas> font_atlas_;
        SettingsWindowShader rect_shader_;
        nao::model::Rect saved_bounds_{};
        bool has_saved_bounds_ = false;
        mutable nao::model::Rect last_synced_bounds_{};
        mutable bool has_synced_bounds_ = false;
    };
} // namespace nao::shell