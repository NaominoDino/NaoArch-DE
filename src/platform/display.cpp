#include "platform/display.hpp"

#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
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

        std::vector<std::string> build_card_candidates(const std::string& preferred_path) {
            std::vector<std::string> paths;
            auto add_unique = [&](const std::string& p) {
                if (!p.empty() && std::find(paths.begin(), paths.end(), p) == paths.end()) {
                    paths.push_back(p);
                }
            };

            add_unique(preferred_path);

            std::vector<std::pair<int, std::string>> discovered;
            std::error_code ec;
            if (std::filesystem::exists("/dev/dri", ec)) {
                for (const auto& entry : std::filesystem::directory_iterator("/dev/dri", ec)) {
                    if (ec) {
                        break;
                    }
                    const std::string name = entry.path().filename().string();
                    if (name.rfind("card", 0) == 0 && name.size() > 4) {
                        char* end = nullptr;
                        const long idx = std::strtol(name.c_str() + 4, &end, 10);
                        if (end != name.c_str() + 4 && *end == '\0' && idx >= 0) {
                            discovered.emplace_back(static_cast<int>(idx), entry.path().string());
                        }
                    }
                }
            }

            std::sort(discovered.begin(), discovered.end(), [](const auto& a, const auto& b) {
                return a.first < b.first;
            });
            for (const auto& [_, p] : discovered) {
                add_unique(p);
            }

            for (int i = 0; i < 8; ++i) {
                add_unique("/dev/dri/card" + std::to_string(i));
            }
            return paths;
        }

        drmModeConnector* find_connected_connector(int drm_fd, drmModeRes* resources) {
            for (int i = 0; i < resources->count_connectors; ++i) {
                drmModeConnector* conn = drmModeGetConnector(drm_fd, resources->connectors[i]);
                if (!conn) {
                    continue;
                }
                if (conn->connection == DRM_MODE_CONNECTED && conn->count_modes > 0) {
                    return conn;
                }
                drmModeFreeConnector(conn);
            }
            return nullptr;
        }

        uint32_t select_crtc_for_connector(int drm_fd, drmModeRes* resources, drmModeConnector* conn) {
            if (conn->encoder_id != 0) {
                if (drmModeEncoder* enc = drmModeGetEncoder(drm_fd, conn->encoder_id)) {
                    const uint32_t crtc = enc->crtc_id;
                    drmModeFreeEncoder(enc);
                    if (crtc != 0) {
                        return crtc;
                    }
                }
            }

            for (int e = 0; e < conn->count_encoders; ++e) {
                drmModeEncoder* enc = drmModeGetEncoder(drm_fd, conn->encoders[e]);
                if (!enc) {
                    continue;
                }
                for (int c = 0; c < resources->count_crtcs; ++c) {
                    if ((enc->possible_crtcs & (1u << c)) != 0) {
                        const uint32_t crtc = resources->crtcs[c];
                        drmModeFreeEncoder(enc);
                        return crtc;
                    }
                }
                drmModeFreeEncoder(enc);
            }
            return 0;
        }

        drmModeModeInfo pick_initial_mode(drmModeConnector* conn) noexcept {
            for (int i = 0; i < conn->count_modes; ++i) {
                if ((conn->modes[i].type & DRM_MODE_TYPE_PREFERRED) != 0) {
                    return conn->modes[i];
                }
            }
            return conn->modes[0];
        }
    } // namespace

    DrmDisplay::DrmDisplay(std::string card_path)
        : card_path_(std::move(card_path)) {
        try {
            init_drm();
            gl_ctx_ = std::make_unique<GbmEglContext>(drm_fd_, mode_.hdisplay, mode_.vdisplay);
        } catch (...) {
            gl_ctx_.reset();
            cleanup_drm();
            throw;
        }
    }

    DrmDisplay::~DrmDisplay() {
        if (saved_crtc_ != nullptr) {
            // Put the text console back instead of leaving our last frame on screen.
            drmModeSetCrtc(drm_fd_, saved_crtc_->crtc_id, saved_crtc_->buffer_id,
                           saved_crtc_->x, saved_crtc_->y, &connector_id_, 1, &saved_crtc_->mode);
            drmModeFreeCrtc(saved_crtc_);
            saved_crtc_ = nullptr;
        }
        gl_ctx_.reset();
        cleanup_drm();
    }

    void DrmDisplay::init_drm() {
        const auto candidates = build_card_candidates(card_path_);

        for (const auto& path : candidates) {
            cleanup_drm();
            drm_fd_ = open(path.c_str(), O_RDWR | O_CLOEXEC);
            if (drm_fd_ < 0) {
                continue;
            }

            drmModeRes* resources = drmModeGetResources(drm_fd_);
            if (!resources) {
                continue;
            }

            drmModeConnector* connected = find_connected_connector(drm_fd_, resources);
            if (!connected) {
                drmModeFreeResources(resources);
                continue;
            }

            const uint32_t crtc = select_crtc_for_connector(drm_fd_, resources, connected);
            if (crtc != 0) {
                card_path_ = path;
                connector_id_ = connected->connector_id;
                crtc_id_ = crtc;
                saved_crtc_ = drmModeGetCrtc(drm_fd_, crtc);
                mode_ = pick_initial_mode(connected);

                connector_modes_.clear();
                connector_modes_.reserve(static_cast<size_t>(connected->count_modes));
                for (int m = 0; m < connected->count_modes; ++m) {
                    connector_modes_.push_back(connected->modes[m]);
                }

                drmModeFreeConnector(connected);
                drmModeFreeResources(resources);
                return;
            }

            drmModeFreeConnector(connected);
            drmModeFreeResources(resources);
        }

        cleanup_drm();
        throw std::runtime_error("DrmDisplay: no connected DRM display with modes found");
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
        release_front_fb();
        if (gl_ctx_) {
            gl_ctx_->recreate_surface(mode_.hdisplay, mode_.vdisplay);
        }
        return true;
    }

    void DrmDisplay::present_frame() {
        if (!gl_ctx_ || drm_fd_ < 0) {
            return;
        }

        gbm_bo* bo = nullptr;
        if (!gl_ctx_->swap_and_lock_front_buffer(bo) || !bo) {
            return;
        }

        uint32_t fb_id = 0;
        const uint32_t handle = gbm_bo_get_handle(bo).u32;
        const uint32_t stride = gbm_bo_get_stride(bo);

        if (drmModeAddFB(drm_fd_, mode_.hdisplay, mode_.vdisplay, 24, 32, stride, handle, &fb_id) == 0) {
            if (drmModeSetCrtc(drm_fd_, crtc_id_, fb_id, 0, 0, &connector_id_, 1, &mode_) == 0) {
                release_front_fb();
                current_fb_id_ = fb_id;
                current_bo_ = bo;
                return;
            }
            drmModeRmFB(drm_fd_, fb_id);
        }

        gl_ctx_->release_buffer(bo);
    }

    void DrmDisplay::release_front_fb() noexcept {
        if (current_fb_id_ != 0 && drm_fd_ >= 0) {
            drmModeRmFB(drm_fd_, current_fb_id_);
            current_fb_id_ = 0;
        }
        if (current_bo_) {
            if (gl_ctx_) {
                gl_ctx_->release_buffer(current_bo_);
            }
            current_bo_ = nullptr;
        }
    }

    void DrmDisplay::cleanup_drm() noexcept {
        release_front_fb();
        if (drm_fd_ >= 0) {
            close(drm_fd_);
            drm_fd_ = -1;
        }
    }
} // namespace nao::platform