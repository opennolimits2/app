#include "engine/collada/converted_geometry.hpp"

#include "engine/allege.hpp"
#include "engine/collada/collada_conversion.hpp"
#include "engine/program_environment.hpp"
#include "engine/scalar_math.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::collada {
ConvertedGeometry::~ConvertedGeometry() = default;

void ConvertedGeometry::assign_weights(VertexWeights const& weights, std::vector<double> const& weight_values, std::size_t joint_count,
                                       std::int32_t source_vertices, VertexSkinning* skinning) const {
    std::size_t pair_index = 0;
    for (std::uint32_t vertex = 0; vertex != weights.count; ++vertex) {
        auto const found = vertex_sets.find(vertex);
        auto const* const vertex_list = found != vertex_sets.end() ? &found->second : nullptr;
        auto const influence_count = weights.vertex_counts[vertex];
        ASSERT(influence_count != 0);
        for (std::uint64_t influence = 0; influence != influence_count; ++influence) {
            auto const joint_index = weights.indices[pair_index];
            ASSERT(joint_count > joint_index);
            auto const weight_index = weights.indices[pair_index + 1];
            ASSERT(weight_index < weight_values.size());
            pair_index += 2;
            if (vertex_list == nullptr || influence > 3 || vertex_list->empty()) {
                continue;
            }
            auto const weight = static_cast<float>(weight_values[weight_index]);
            for (auto const destination : *vertex_list) {
                ASSERT(destination < static_cast<std::uint32_t>(source_vertices));
                auto& target = skinning[destination].influences[influence];
                target.weight = weight;
                target.bone = static_cast<std::int32_t>(joint_index);
            }
        }
    }
}
}
