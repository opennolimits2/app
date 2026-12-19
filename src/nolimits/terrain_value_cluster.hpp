#pragma once

#include <cstdint>
#include <vector>

namespace nolimits {
struct TerrainValueCluster {
    float value = 0;
    std::int32_t count = 0;
    std::vector<float> members;

    bool has_identical_member(float candidate) const;
};
}
