#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct PathCurbSegment {
    engine::Vector3<float> start;
    engine::Vector3<float> end;
    float accumulated_length = 0;
    std::int32_t path_index = -1;
    bool start_open = false;
    bool end_open = false;
    std::uint8_t curb_material_index = 0xff;

    engine::Vector3<float>& point_of_side(std::uint32_t side);
    bool& open_of_side(std::uint32_t side);
};
}
