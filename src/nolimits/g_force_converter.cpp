#include "nolimits/g_force_converter.hpp"

#include "nolimits/units.hpp"

namespace nolimits {
double GForceConverter::convert(double value) const {
    return units::g_force(value);
}

double GForceConverter::convert_back(double value) const {
    return units::acceleration(value);
}

GForceConverter& GForceConverter::instance() {
    static GForceConverter converter;
    return converter;
}
}
