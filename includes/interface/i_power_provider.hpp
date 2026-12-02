#pragma once

#include "platform/battery_info.hpp"
#include <string>

namespace nao::interface {
    class IPowerProvider {
    public:
        virtual ~IPowerProvider() = default;

        [[nodiscard]] virtual nao::platform::BatteryInfo read_battery() const = 0;
        [[nodiscard]] virtual std::string format_clock(const std::string& fmt) const = 0;
    };
} // namespace nao::interface