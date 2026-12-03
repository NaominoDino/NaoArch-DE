#pragma once

#include <cstdint>
#include <vector>

namespace nao::interface {
    struct DisplayMode {
        uint32_t width = 0;
        uint32_t height = 0;
        uint32_t refresh_hz = 60;
    };

    class IDisplay {
    public:
        virtual ~IDisplay() = default;

        [[nodiscard]] virtual uint32_t width() const noexcept = 0;
        [[nodiscard]] virtual uint32_t height() const noexcept = 0;
        [[nodiscard]] virtual uint32_t refresh_hz() const noexcept = 0;
        [[nodiscard]] virtual std::vector<DisplayMode> available_modes() const = 0;
        [[nodiscard]] virtual bool set_mode(uint32_t width, uint32_t height, uint32_t refresh_hz) = 0;
        virtual void present_frame() = 0;
    };
} // namespace nao::interface