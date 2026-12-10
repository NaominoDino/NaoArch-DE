#pragma once

#include "interface/i_settings_page.hpp"

namespace nao::shell {
    class IDisplayPageBuilder : public ISettingsPageBuilder {
    public:
        ~IDisplayPageBuilder() override = default;
        SettingsPage page() const noexcept override { return SettingsPage::Display; }
    };
} // namespace nao::shell