#include "nolimits/background_height_grid.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <set>
#include <vector>

namespace nolimits {

bool HeightGrid::is_blocked(std::int32_t x, std::int32_t y) const {
    return cells.data()[static_cast<std::int32_t>(width * y + x)] > blocking_threshold;
}

float HeightGrid::step_cost(std::int32_t from_x, std::int32_t from_y, std::int32_t to_x, std::int32_t to_y) const {
    auto const height_value = cells.data()[static_cast<std::int32_t>(width * to_y + to_x)];
    auto const orthogonal = from_y == to_y || from_x == to_x;
    auto const step = orthogonal ? 1.0 : 0x1.6a09e6p0;
    auto const squared = height_value * height_value;
    return static_cast<float>(static_cast<double>(squared) * 1000.0 + step);
}

HeightGrid::~HeightGrid() = default;
}
