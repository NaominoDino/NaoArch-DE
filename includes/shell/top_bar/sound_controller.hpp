#pragma once

#include "model/sound/sound_popup_layout.hpp"

#include <functional>
#include <string>
#include <vector>

namespace nao::shell {
    class SoundController final {
    public:
        using StateChangedCallback = std::function<void(const nao::model::SoundState&)>;

        SoundController();

        [[nodiscard]] const nao::model::SoundState& state() const noexcept { return state_; }
        [[nodiscard]] const std::vector<nao::model::AudioDeviceItem>& devices() const noexcept {
            return state_.devices;
        }

        void set_on_state_changed(StateChangedCallback cb);

        bool refresh_devices();
        bool set_active_device(const std::string& device_id);
        bool set_volume(int percent, bool apply_backend = true);
        void flush_volume_backend();
        bool step_volume(int delta_percent);
        bool toggle_mute();
        bool set_muted(bool muted);

        bool set_hovered(bool hovered);
        bool set_popup_open(bool open);
        bool toggle_popup();
        bool set_dragging_volume(bool dragging);

    private:
        void notify_state_changed();
        bool apply_volume_backend(int percent) const;
        bool apply_mute_backend(bool muted) const;
        bool apply_default_device_backend(const std::string& device_id) const;
        std::vector<nao::model::AudioDeviceItem> query_devices_backend(
            std::string& out_default_id
        ) const;

        nao::model::SoundState state_{};
        std::string pinned_device_id_;
        StateChangedCallback on_state_changed_;
    };
} // namespace nao::shell