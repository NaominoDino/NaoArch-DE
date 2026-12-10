#pragma once

#include "interface/i_settings_page.hpp"

namespace nao::shell {
    class ITopBarPageBuilder : public ISettingsPageBuilder {
    public:
        ~ITopBarPageBuilder() override = default;
        SettingsPage page() const noexcept override { return SettingsPage::TopBar; }
    };
} // namespace nao::shell