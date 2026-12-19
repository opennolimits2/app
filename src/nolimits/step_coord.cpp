#include "nolimits/step_coord.hpp"

#include "nolimits/base_track.hpp"
#include "nolimits/track_range.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
std::int32_t StepCoord::floor() const {
    return static_cast<std::int32_t>(std::floor(value));
}

double StepCoord::fraction() const {
    return value - std::floor(value);
}

std::int32_t StepCoord::rounded() const {
    auto half = value >= 0 ? 0.5 : -0x1.ffffffffffffcp-2;
    return static_cast<std::int32_t>(value + half);
}

std::int32_t StepCoord::ceiling() const {
    return static_cast<std::int32_t>(std::ceil(value));
}

StepCoord StepCoord::clamped(double lower, double upper) const {
    auto const upper_limited = value < upper ? value : upper;
    return {.value = value > lower ? upper_limited : lower};
}

StepCoord StepCoord::wrapped_at_circuit_end(Track track) const {
    if (track.is_closed_circuit() && value == track.base_track->upper_step_coord().value) {
        return {};
    }
    return *this;
}
}
