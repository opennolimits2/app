#include "nolimits/terrain_value_clusters.hpp"

#include "engine/allege.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/terrain_value_cluster.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace nolimits {

std::size_t TerrainValueClusters::size() const {
    return clusters.size();
}

float TerrainValueClusters::value_at(std::size_t index) const {
    ASSERT_VECTOR_INDEX(index, clusters.size());
    return clusters.data()[index].value;
}

float TerrainValueClusters::value_or_zero(std::size_t index) const {
    return size() > index ? value_at(index) : 0.0f;
}

void TerrainValueClusters::add(float value) {
    for (auto& cluster : clusters) {
        if (cluster.has_identical_member(value)) {
            ++cluster.count;
            return;
        }
    }
    for (auto& cluster : clusters) {
        if (engine::within_relative_tolerance(value, cluster.value, 0.001f)) {
            cluster.members.push_back(value);
            ++cluster.count;
            return;
        }
    }
    auto& created = clusters.emplace_back();
    created.value = value;
    created.count = 1;
    created.members.push_back(value);
}

std::int32_t TerrainValueClusters::index_from_value(float value) const {
    std::int32_t index = 0;
    for (auto const& cluster : clusters) {
        if (cluster.has_identical_member(value)) {
            return index;
        }
        ++index;
    }
    return -1;
}

std::uint32_t TerrainValueClusters::clamped_index_from_value(float value, std::uint32_t limit) const {
    std::uint32_t index = 0;
    for (auto const& cluster : clusters) {
        if (cluster.has_identical_member(value)) {
            return index < limit ? index : limit - 1;
        }
        ++index;
    }
    return 0;
}

void TerrainValueClusters::sort_by_count_descending() {
    std::stable_sort(clusters.begin(), clusters.end(), [](TerrainValueCluster const& left, TerrainValueCluster const& right) {
        return static_cast<std::uint32_t>(left.count) > static_cast<std::uint32_t>(right.count);
    });
}

}
