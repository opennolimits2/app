#include "nolimits/imperial_unit_system.hpp"

#include "nolimits/imperial_unit_dist_converter.hpp"
#include "nolimits/imperial_unit_speed_converter.hpp"
#include "nolimits/unit_system_calls.hpp"

namespace nolimits {
ImperialUnitSystem::ImperialUnitSystem() {
    imperial = 1;
}

char const* ImperialUnitSystem::length_unit_name() const {
    return "ft";
}

char const* ImperialUnitSystem::speed_unit_name() const {
    return "mph";
}

engine::gui::Converter* ImperialUnitSystem::distance_converter() const {
    static ImperialUnitDistConverter converter;
    return &converter;
}

engine::gui::Converter* ImperialUnitSystem::speed_converter() const {
    static ImperialUnitSpeedConverter converter;
    return &converter;
}

char const* ImperialUnitSystem::acceleration_unit_name() const {
    return "ft/sec^2";
}
}
