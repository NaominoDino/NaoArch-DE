#pragma once

#include "model/brightness/brightness_state.hpp"

#include <string>

namespace nao::interface {
    class IBrightnessBackend {
    public:
        virtual ~IBrightnessBackend() = default;

        [[nodiscard]] virtual bool available() const noexcept = 0;
        [[nodiscard]] virtual const std::string& device_path() const noexcept = 0;

        [[nodiscard]] virtual nao::model::BrightnessStatus query_status() const = 0;
        [[nodiscard]] virtual bool set_raw_brightness(int raw_value) const = 0;
        [[nodiscard]] virtual bool set_percent(int percent) const = 0;
        [[nodiscard]] virtual bool step_percent(int delta_percent) const = 0;
    };
} // namespace nao::interface