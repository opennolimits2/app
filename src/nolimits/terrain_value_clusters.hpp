#pragma once

#include "nolimits/terrain_value_cluster.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct TerrainValueClusters {
    std::vector<TerrainValueCluster> clusters;

    std::size_t size() const;
    float value_at(std::size_t index) const;
    float value_or_zero(std::size_t index) const;
    void add(float value);
    std::int32_t index_from_value(float value) const;
    std::uint32_t clamped_index_from_value(float value, std::uint32_t limit) const;
    void sort_by_count_descending();
};
}
