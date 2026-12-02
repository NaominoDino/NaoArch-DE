#pragma once

#include "interface/i_layout_engine.hpp"
#include "model/shell_layout.hpp"

#include <vector>

namespace nao::shell {
    class StandardBarLayoutEngine final : public nao::interface::ILayoutEngine {
    public:
        [[nodiscard]] nao::model::ShellLayout compute(
            int screen_w,
            int screen_h,
            const nao::model::BarMetricsConfig& metrics,
            const std::vector<nao::model::AppConfigItem>& apps
        ) const override;
    };
} // namespace nao::shell