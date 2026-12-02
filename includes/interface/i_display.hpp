#pragma once

#include <cstdint>

namespace nao::interface {
    class IDisplay {
    public:
        virtual ~IDisplay() = default;

        [[nodiscard]] virtual uint32_t width() const noexcept = 0;
        [[nodiscard]] virtual uint32_t height() const noexcept = 0;
        virtual void present_frame() = 0;
    };
} // namespace nao::interface