#pragma once

#include <string>

namespace nao::model {
    struct BrightnessStatus {
        bool available = false;
        int current = 0;
        int max = 0;
        int percent = 0; // Clamped [0, 100]
        std::string device_name;
    };

    struct BrightnessState {
        bool available = false;
        int percent = 0;
        int current = 0;
        int max = 0;
        bool hovered = false;
        bool popup_open = false;
        bool dragging = false;
        std::string device_name;
    };
} // namespace nao::model