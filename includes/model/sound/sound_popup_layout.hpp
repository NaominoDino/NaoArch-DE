#pragma once

#include "model/shell_layout.hpp"

#include <string>
#include <vector>

namespace nao::model {
    struct AudioDeviceItem {
        std::string id;
        std::string label;
        bool active = false;
    };

    struct SoundState {
        int volume_percent = 50;
        bool muted = false;
        bool popup_open = false;
        bool hovered = false;
        bool dragging_volume = false;
        std::string active_device_id;
        std::vector<AudioDeviceItem> devices;
    };

    struct SoundDeviceRowLayout {
        std::string id;
        Rect rect{};
    };

    struct SoundPopupLayout {
        Rect panel{};
        Rect header{};
        Rect mute_button{};
        Rect track{};
        Rect fill{};
        Rect thumb{};
        std::vector<SoundDeviceRowLayout> device_rows;
    };
} // namespace nao::model