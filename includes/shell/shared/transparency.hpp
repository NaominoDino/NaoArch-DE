#pragma once

#include "shell/bottom_bar/bottom_bar_config_loader.hpp"

#include <algorithm>

namespace nao::shell {
    inline float transparency_to_alpha_scale(int transparency_percent) noexcept {
        const int clamped = std::clamp(transparency_percent, 0, 100);
        return 1.0f - (static_cast<float>(clamped) / 100.0f);
    }

    inline RgbaColor apply_transparency(const RgbaColor& color, int transparency_percent) noexcept {
        RgbaColor out = color;
        out.a = std::clamp(color.a * transparency_to_alpha_scale(transparency_percent), 0.0f, 1.0f);
        return out;
    }

    class ITransparencyConfigurable {
    public:
        virtual ~ITransparencyConfigurable() = default;
        virtual void set_transparency(int transparency_percent) noexcept = 0;
        [[nodiscard]] virtual int transparency() const noexcept = 0;
    };
} // namespace nao::shell