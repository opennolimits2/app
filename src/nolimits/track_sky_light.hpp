#pragma once

#include "nolimits/track_trace.hpp"

#include <cstdint>

namespace nolimits {

struct Track;

std::uint32_t sky_light_color(float sky_light);

bool track_sky_light_varies(std::int32_t count, Track const* track, double track_length, double range_length, double from, double to);

}
