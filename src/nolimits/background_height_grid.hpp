#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct HeightGrid {
    virtual ~HeightGrid();

    std::int32_t width = 0;
    std::int32_t height = 0;
    std::vector<float> cells;
    float blocking_threshold = 0;

    bool is_blocked(std::int32_t x, std::int32_t y) const;
    float step_cost(std::int32_t from_x, std::int32_t from_y, std::int32_t to_x, std::int32_t to_y) const;
};
}
