#pragma once

#include "model/shell_layout.hpp"
#include <vector>

namespace nao::interface {
    class ILayoutEngine {
    public:
        virtual ~ILayoutEngine() = default;

        [[nodiscard]] virtual nao::model::ShellLayout compute(
            int screen_w,
            int screen_h,
            const nao::model::BarMetricsConfig& metrics,
            const std::vector<nao::model::AppConfigItem>& apps
        ) const = 0;
    };
} // namespace nao::interface