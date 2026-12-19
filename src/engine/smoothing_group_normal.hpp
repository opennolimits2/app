#pragma once

#include "engine/linear_algebra.hpp"
#include "engine/vector.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <vector>

namespace engine {
struct SmoothingGroupNormal {
    std::uint32_t groups;
    Vector3<float> normal;

    static void add(std::vector<SmoothingGroupNormal>& entries, std::uint32_t groups, Vector3<float> const& normal);
};
}
