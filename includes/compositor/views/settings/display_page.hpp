#pragma once

#include "interface/i_display_page.hpp"

namespace nao::shell {
    class DisplayPageBuilder final : public IDisplayPageBuilder {
    public:
        void build(PageBuildContext& ctx, int& io_raw_y) const override;
    };
} // namespace nao::shell