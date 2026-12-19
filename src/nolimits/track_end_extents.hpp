#pragma once

#include <cstddef>

namespace nolimits {
struct TrackEndExtents {
    double first_lateral = 0;
    double second_lateral = 0;
    double first_slope = 0;
    double second_slope = 0;
    double first_shift = 0;
    double second_shift = 0;
    double first_radius = 0;
    double first_radius_offset = 0;
    double second_radius = 0;
    double second_radius_offset = 0;
};
}
