#pragma once

#include "engine/linear_algebra.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <map>

namespace engine {
struct CornerIndices {
    std::map<std::array<std::int32_t, 5>, std::int32_t> lookup;

    std::uint64_t index_or_add(std::int32_t first, std::int32_t second, std::int32_t third, std::int32_t fourth, std::int32_t fifth);
};
}
