#include "nolimits/metric_unit_system.hpp"

#include "nolimits/dummy_converter.hpp"
#include "nolimits/metric_unit_speed_converter.hpp"
#include "nolimits/unit_system_calls.hpp"

namespace nolimits {
MetricUnitSystem::MetricUnitSystem() {
    imperial = 0;
}

char const* MetricUnitSystem::length_unit_name() const {
    return "m";
}

char const* MetricUnitSystem::speed_unit_name() const {
    return "km/h";
}

double MetricUnitSystem::length_to_unit(double value) const {
    return value;
}

double MetricUnitSystem::length_from_unit(double value) const {
    return value;
}

engine::gui::Converter* MetricUnitSystem::distance_converter() const {
    static DummyConverter converter;
    return &converter;
}

engine::gui::Converter* MetricUnitSystem::speed_converter() const {
    static MetricUnitSpeedConverter converter;
    return &converter;
}

double MetricUnitSystem::acceleration_to_unit(double value) const {
    return value;
}

char const* MetricUnitSystem::acceleration_unit_name() const {
    return "m/s^2";
}
}
