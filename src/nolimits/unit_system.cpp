#include "nolimits/imperial_unit_dist_converter.hpp"

#include "nolimits/imperial_unit_speed_converter.hpp"
#include "nolimits/imperial_unit_system.hpp"
#include "nolimits/metric_unit_speed_converter.hpp"
#include "nolimits/metric_unit_system.hpp"
#include "nolimits/unit_system.hpp"
#include "nolimits/units.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace nolimits {

namespace {

constexpr std::uint32_t MAXIMUM_PRECISION = 0x14;
constexpr double FEET_FACTOR = 0.3048;
constexpr auto METERS_PER_MILE = 1609.0;
constexpr auto SECONDS_PER_HOUR = 3600.0;
}

char const* current_length_unit_name() {
    return unit_system().get()->length_unit_name();
}

double current_length_to_unit(double value) {
    return unit_system().get()->length_to_unit(value);
}

double MetricUnitSpeedConverter::convert(double value) const {
    return units::kmh(value);
}

double MetricUnitSpeedConverter::convert_back(double value) const {
    return units::speed(value);
}

double ImperialUnitDistConverter::convert(double value) const {
    return value / FEET_FACTOR;
}

double ImperialUnitDistConverter::convert_back(double value) const {
    return value * FEET_FACTOR;
}

double ImperialUnitSpeedConverter::convert(double value) const {
    return value / METERS_PER_MILE * SECONDS_PER_HOUR;
}

double ImperialUnitSpeedConverter::convert_back(double value) const {
    return value * METERS_PER_MILE / SECONDS_PER_HOUR;
}

void MetricUnitSystem::format_length(double value, std::uint32_t precision, std::int32_t size, char* buffer) const {
    if (precision > MAXIMUM_PRECISION || size < 1) {
        return;
    }
    auto const converted = length_to_unit(value);
    std::snprintf(buffer, static_cast<std::size_t>(size), "%.*f m", static_cast<int>(precision), converted);
}

void MetricUnitSystem::format_speed(double value, std::uint32_t precision, std::int32_t size, char* buffer) const {
    if (precision > MAXIMUM_PRECISION || size < 1) {
        return;
    }
    auto const converted = speed_to_unit(value);
    std::snprintf(buffer, static_cast<std::size_t>(size), "%.*f km/h", static_cast<int>(precision), converted);
}

double MetricUnitSystem::speed_to_unit(double value) const {
    return units::kmh(value);
}

double MetricUnitSystem::speed_from_unit(double value) const {
    return units::speed(value);
}

void ImperialUnitSystem::format_length(double value, std::uint32_t precision, std::int32_t size, char* buffer) const {
    if (precision > MAXIMUM_PRECISION || size < 1) {
        return;
    }
    auto const converted = length_to_unit(value);
    std::snprintf(buffer, static_cast<std::size_t>(size), "%.*f ft", static_cast<int>(precision), converted);
}

void ImperialUnitSystem::format_speed(double value, std::uint32_t precision, std::int32_t size, char* buffer) const {
    if (precision > MAXIMUM_PRECISION || size < 1) {
        return;
    }
    auto const converted = speed_to_unit(value);
    std::snprintf(buffer, static_cast<std::size_t>(size), "%.*f mph", static_cast<int>(precision), converted);
}

double ImperialUnitSystem::length_to_unit(double value) const {
    return value / FEET_FACTOR;
}

double ImperialUnitSystem::length_from_unit(double value) const {
    return value * FEET_FACTOR;
}

double ImperialUnitSystem::speed_to_unit(double value) const {
    return value / METERS_PER_MILE * SECONDS_PER_HOUR;
}

double ImperialUnitSystem::speed_from_unit(double value) const {
    return value * METERS_PER_MILE / SECONDS_PER_HOUR;
}

double ImperialUnitSystem::acceleration_to_unit(double value) const {
    return value / FEET_FACTOR;
}

}
