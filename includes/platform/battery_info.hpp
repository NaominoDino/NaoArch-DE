#pragma once
#include <string>

namespace nao::platform {
    struct BatteryInfo {
        bool available = false;
        int capacity = 0;
        std::string status = "Unknown";

        [[nodiscard]] bool is_charging() const noexcept {
            return status == "Charging";
        }
    };
} // namespace nao::platform