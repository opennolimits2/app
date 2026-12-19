#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct PathData {
    std::array<double, 6> positions;
    double heading = 0;
    double length = 0;
    double radius = 0;
    double sweep = 0;
    engine::Vector3<double> arc_center;
    float width;
    std::uint8_t path_material_index = 0xff;
    std::uint8_t curb_material_index = 0xff;
    bool curved;
    bool adjust_terrain = false;
    bool end_mode = false;
};
}
