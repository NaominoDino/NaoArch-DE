#pragma once

#include <optional>

namespace nao::interface {
    struct PointerEvent {
        double x = 0.0;
        double y = 0.0;
        bool left_clicked = false;
    };

    class IInputSource {
    public:
        virtual ~IInputSource() = default;

        [[nodiscard]] virtual int poll_fd() const noexcept = 0;
        virtual std::optional<PointerEvent> poll_pointer() = 0;
    };
} // namespace nao::interface