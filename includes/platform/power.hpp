#pragma once

#include "interface/i_power_provider.hpp"
#include "platform/battery_info.hpp"

#include <string>

namespace nao::platform {
    class SysfsPowerProvider final : public nao::interface::IPowerProvider {
    public:
        explicit SysfsPowerProvider(std::string device = "BAT0");

        [[nodiscard]] BatteryInfo read_battery() const override;
        [[nodiscard]] std::string format_clock(const std::string& fmt) const override;

    private:
        std::string device_;
    };
} // namespace nao::platform