#include "nolimits/profile_point.hpp"

#include "engine/scalar_math.hpp"
#include "nolimits/coaster.hpp"

#include <cmath>

namespace nolimits {
float ProfilePoint::segment_length(ProfilePoint const& to) const {
    auto const offset_x = to.position.x - position.x;
    auto const offset_y = to.position.y - position.y;
    return std::sqrt(offset_x * offset_x + offset_y * offset_y);
}
}
