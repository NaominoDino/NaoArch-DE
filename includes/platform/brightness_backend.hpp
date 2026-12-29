#pragma once

#include "interface/i_brightness_backend.hpp"

#include <string>

namespace nao::platform {
    class BrightnessBackend final : public nao::interface::IBrightnessBackend {
    public:
        BrightnessBackend();
        explicit BrightnessBackend(std::string device_path);

        [[nodiscard]] bool available() const noexcept override;
        [[nodiscard]] const std::string& device_path() const noexcept override { return device_path_; }

        [[nodiscard]] nao::model::BrightnessStatus query_status() const override;
        [[nodiscard]] bool set_raw_brightness(int raw_value) const override;
        [[nodiscard]] bool set_percent(int percent) const override;
        [[nodiscard]] bool step_percent(int delta_percent) const override;

    private:
        void discover_device();

        std::string device_path_;
        std::string device_name_;
        int cached_max_ = 0;
    };
} // namespace nao::platform