#pragma once

#include <cstdint>

namespace engine {

enum class SortOrder : std::uint8_t {
    sort = 0,
    fake_water = 1,
    sort_without_depth_write = 2,
    opaque = 3,
    automatic = 4,
};

}
