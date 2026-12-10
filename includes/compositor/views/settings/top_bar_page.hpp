#pragma once

#include "interface/i_top_bar_page.hpp"

namespace nao::shell {
    class TopBarPageBuilder final : public ITopBarPageBuilder {
    public:
        void build(PageBuildContext& ctx, int& io_raw_y) const override;
    };
} // namespace nao::shell