#pragma once

#include "engine/object_corner.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace engine {
struct ObjectFace {
    std::int32_t material_index = -1;
    std::int32_t smoothing_group = 0;
    std::uint64_t corner_count = 0;
    std::array<ObjectCorner, 4> inline_corners = {};
    std::vector<ObjectCorner> extra_corners;

    void add_corner(ObjectCorner const& corner);
};
}
