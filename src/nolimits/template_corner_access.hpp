#pragma once

#include "engine/allege.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

inline std::int32_t template_corner_at(std::vector<std::int32_t> const& corners, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, corners.size());
    return corners[index];
}

}
