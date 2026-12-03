#include "compositor/hover.hpp"

namespace nao::shell {
    int hover_style_to_index(HoverStyle style) noexcept {
        switch (style) {
            case HoverStyle::Pill: return 0;
            case HoverStyle::Outline: return 1;
            case HoverStyle::Corners: return 2;
        }
        return 0;
    }

    HoverStyle hover_style_from_index(int index) noexcept {
        switch (index) {
            case 1: return HoverStyle::Outline;
            case 2: return HoverStyle::Corners;
            case 0:
            default: return HoverStyle::Pill;
        }
    }
} // namespace nao::shell