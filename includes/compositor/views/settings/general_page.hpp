#pragma once

#include "interface/i_settings_page.hpp"

namespace nao::shell {
    class GeneralPageBuilder final : public ISettingsPageBuilder {
    public:
        SettingsPage page() const noexcept override { return SettingsPage::General; }
        void build(PageBuildContext& ctx, int& io_raw_y) const override;
    };
} // namespace nao::shell