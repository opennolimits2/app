#include "nolimits/path_curb_segment.hpp"

#include "nolimits/path_geometry.hpp"
#include "nolimits/paths.hpp"

#include <cstdint>

namespace nolimits {
engine::Vector3<float>& PathCurbSegment::point_of_side(std::uint32_t side) {
    return side == 0 ? start : end;
}

bool& PathCurbSegment::open_of_side(std::uint32_t side) {
    return side == 0 ? start_open : end_open;
}
}
