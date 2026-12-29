#pragma once

#include "model/shell_layout.hpp"

namespace nao::model {
    struct BrightnessPopupLayout {
        Rect panel{};
        Rect track{};
        Rect fill{};
        Rect knob{};
    };
} // namespace nao::model