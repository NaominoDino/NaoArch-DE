#pragma once

#include "compositor/views/settings/settings_common.hpp"

namespace nao::shell {
    class AppsPageBuilder final : public ISettingsPageBuilder {
    public:
        SettingsPage page() const noexcept override { return SettingsPage::Apps; }
        void build(PageBuildContext& ctx, int& io_raw_y) const override;
    };
} // namespace nao::shell