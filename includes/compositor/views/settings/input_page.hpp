#pragma once

#include "interface/i_settings_page.hpp"

namespace nao::shell {
    class InputPageBuilder final : public ISettingsPageBuilder {
    public:
        SettingsPage page() const noexcept override { return SettingsPage::Input; }
        void build(PageBuildContext& ctx, int& io_raw_y) const override;
    };
} // namespace nao::shell