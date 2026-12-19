#pragma once

#include <cstdint>

namespace nolimits {

struct Track;

struct StepCoord {
    double value = 0;

    std::int32_t floor() const;
    double fraction() const;
    std::int32_t rounded() const;
    std::int32_t ceiling() const;
    StepCoord clamped(double lower, double upper) const;
    StepCoord wrapped_at_circuit_end(Track track) const;
};

}
