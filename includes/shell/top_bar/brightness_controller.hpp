#pragma once

#include "interface/i_brightness_backend.hpp"
#include "model/brightness/brightness_state.hpp"

#include <chrono>
#include <functional>
#include <memory>

namespace nao::shell {
    class BrightnessController final {
    public:
        using StateChangedCallback = std::function<void(const nao::model::BrightnessState& state)>;

        BrightnessController();
        explicit BrightnessController(std::unique_ptr<nao::interface::IBrightnessBackend> backend);

        void set_on_state_changed(StateChangedCallback cb) noexcept {
            on_state_changed_ = std::move(cb);
        }

        [[nodiscard]] const nao::model::BrightnessState& state() const noexcept { return state_; }
        [[nodiscard]] bool available() const noexcept { return state_.available; }
        [[nodiscard]] int percent() const noexcept { return state_.percent; }

        void set_hovered(bool hovered) noexcept;
        void set_popup_open(bool open) noexcept;
        void toggle_popup() noexcept;
        void set_dragging(bool dragging) noexcept;

        bool poll(bool force = false);
        bool set_percent(int percent);
        bool step_percent(int delta_percent);

        void set_poll_interval(std::chrono::milliseconds interval) noexcept {
            poll_interval_ = interval;
        }

    private:
        void notify_state_changed();

        std::unique_ptr<nao::interface::IBrightnessBackend> backend_;
        nao::model::BrightnessState state_{};
        std::chrono::milliseconds poll_interval_{1000};
        std::chrono::steady_clock::time_point last_poll_{};
        StateChangedCallback on_state_changed_{};
    };
} // namespace nao::shell