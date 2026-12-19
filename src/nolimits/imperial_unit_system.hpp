#pragma once

#include "engine/gui/gui_converter.hpp"
#include "nolimits/main_run.hpp"

#include <cstdint>

namespace nolimits {
struct ImperialUnitSystem : UnitSystem {
    ImperialUnitSystem();
    void format_length(double value, std::uint32_t precision, std::int32_t size, char* buffer) const override;
    void format_speed(double value, std::uint32_t precision, std::int32_t size, char* buffer) const override;
    char const* length_unit_name() const override;
    char const* speed_unit_name() const override;
    double length_to_unit(double value) const override;
    double length_from_unit(double value) const override;
    double speed_to_unit(double value) const override;
    double speed_from_unit(double value) const override;
    engine::gui::Converter* distance_converter() const override;
    engine::gui::Converter* speed_converter() const override;
    double acceleration_to_unit(double value) const override;
    char const* acceleration_unit_name() const override;
};
}
