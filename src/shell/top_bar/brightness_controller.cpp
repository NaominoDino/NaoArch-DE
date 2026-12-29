#include "shell/top_bar/brightness_controller.hpp"

#include "platform/brightness_backend.hpp"

#include <algorithm>
#include <utility>

namespace nao::shell {
    BrightnessController::BrightnessController()
        : BrightnessController(std::make_unique<nao::platform::BrightnessBackend>()) {}

    BrightnessController::BrightnessController(
        std::unique_ptr<nao::interface::IBrightnessBackend> backend
    )
        : backend_(std::move(backend)) {
        poll(true);
    }

    void BrightnessController::set_hovered(bool hovered) noexcept {
        if (state_.hovered == hovered) {
            return;
        }
        state_.hovered = hovered;
        notify_state_changed();
    }

    void BrightnessController::set_popup_open(bool open) noexcept {
        if (state_.popup_open == open) {
            return;
        }
        state_.popup_open = open;
        if (!open) {
            state_.dragging = false;
        }
        notify_state_changed();
    }

    void BrightnessController::toggle_popup() noexcept {
        set_popup_open(!state_.popup_open);
    }

    void BrightnessController::set_dragging(bool dragging) noexcept {
        if (state_.dragging == dragging) {
            return;
        }
        state_.dragging = dragging;
        notify_state_changed();
    }

    bool BrightnessController::poll(bool force) {
        const auto now = std::chrono::steady_clock::now();
        if (!force && last_poll_.time_since_epoch().count() != 0 &&
            (now - last_poll_) < poll_interval_) {
            return false;
        }
        last_poll_ = now;

        if (state_.dragging || backend_ == nullptr) {
            return false;
        }

        const auto status = backend_->query_status();
        const bool changed =
            (state_.available != status.available) ||
            (state_.percent != status.percent) ||
            (state_.current != status.current) ||
            (state_.max != status.max) ||
            (state_.device_name != status.device_name);

        state_.available = status.available;
        state_.percent = status.percent;
        state_.current = status.current;
        state_.max = status.max;
        state_.device_name = status.device_name;

        if (changed) {
            notify_state_changed();
        }
        return changed;
    }

    bool BrightnessController::set_percent(int percent) {
        const int clamped = std::clamp(percent, 0, 100);
        if (backend_ == nullptr || !backend_->set_percent(clamped)) {
            return false;
        }

        last_poll_ = std::chrono::steady_clock::now();
        const auto status = backend_->query_status();

        const bool changed =
            (state_.available != status.available) ||
            (state_.percent != status.percent) ||
            (state_.current != status.current) ||
            (state_.max != status.max) ||
            (state_.device_name != status.device_name);

        state_.available = status.available;
        state_.percent = status.percent;
        state_.current = status.current;
        state_.max = status.max;
        state_.device_name = status.device_name;

        if (changed) {
            notify_state_changed();
        }
        return true;
    }

    bool BrightnessController::step_percent(int delta_percent) {
        const int base = state_.available ? state_.percent : 0;
        return set_percent(base + delta_percent);
    }

    void BrightnessController::notify_state_changed() {
        if (on_state_changed_) {
            on_state_changed_(state_);
        }
    }
} // namespace nao::shell