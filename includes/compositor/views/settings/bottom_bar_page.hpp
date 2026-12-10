#pragma once

#include "interface/i_settings_page.hpp"

namespace nao::shell {
    class BottomBarPageBuilder final : public ISettingsPageBuilder {
    public:
        SettingsPage page() const noexcept override { return SettingsPage::BottomBar; }
        void build(PageBuildContext& ctx, int& io_raw_y) const override;
    };
} // namespace nao::shell