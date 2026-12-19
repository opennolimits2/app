#pragma once

#include "nolimits/track.hpp"

#include <array>
#include <cstddef>

namespace nolimits {

struct TrackSegmentBuildContext;

struct ProfileSweep {
    double first_offset = 0;
    double second_offset = 0;
    double start_position = 0;
    double end_position = 0;
    double length = 0;
};

}
