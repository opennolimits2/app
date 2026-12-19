#include "nolimits/terrain_value_cluster.hpp"

#include "engine/scalar_math.hpp"

#include <bit>
#include <cstdint>

namespace nolimits {
bool TerrainValueCluster::has_identical_member(float candidate) const {
    for (auto const member : members) {
        if (std::bit_cast<std::uint32_t>(member) == std::bit_cast<std::uint32_t>(candidate)) {
            return true;
        }
    }
    return false;
}
}
