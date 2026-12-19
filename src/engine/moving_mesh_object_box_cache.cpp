#include "engine/moving_mesh_object_box_cache.hpp"

#include "engine/allege.hpp"
#include "engine/bone_matrix.hpp"
#include "engine/get_vertex_pos_at.hpp"
#include "engine/graph_tools.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/moving_mesh_object.hpp"
#include "engine/nlvm/nlvm_native_math3d.hpp"
#include "engine/node_cache.hpp"
#include "engine/standard_mesh.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <new>
#include <stdexcept>
#include <vector>

namespace engine {
namespace {

struct BuildState {
    std::vector<BoneMatrix> bone_matrices;
    std::vector<Vector3<float>> vertices;
    NodeCache node_cache;
};
}

MovingMeshObjectBoxCache::~MovingMeshObjectBoxCache() = default;

void MovingMeshObjectBoxCache::build(MeshBase* mesh) {
    boxes.clear();
    if (mesh->part_count == 0) {
        return;
    }
    start_time = static_cast<double>(std::numeric_limits<float>::max());
    end_time = -static_cast<double>(std::numeric_limits<float>::max());
    if (mesh->part_count >= 1) {
        for (std::int32_t index = 0; index != mesh->part_count; ++index) {
            auto* const bone_node = mesh->parts[index].bone_node;
            ASSERT(bone_node != nullptr);
            double minimum = 0;
            double maximum = 0;
            if (bone_node->time_range(&minimum, &maximum)) {
                if (minimum < start_time) {
                    start_time = minimum;
                }
                if (maximum > end_time) {
                    end_time = maximum;
                }
            }
        }
    }
    if (mesh->part_count < 1 || start_time > end_time) {
        start_time = 0;
        end_time = 0;
    }
    double time = start_time;
    BuildState state;
    auto const vertex_count = mesh->get_vertex_count();
    auto const vertex_total = static_cast<std::size_t>(static_cast<std::int64_t>(vertex_count));
    state.vertices.resize(vertex_total);
    auto const* const skinning = mesh->skinning_weight_count != 0 ? mesh->skinning_weights.data() : nullptr;
    if (!(time <= end_time)) {
        return;
    }
    do {
        build_bone_matrices(state.bone_matrices, mesh, &state.node_cache, time);
        if (vertex_count >= 1) {
            auto const* influences = skinning;
            for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(vertex_count); ++index, ++influences) {
                Vector3<float> point;
                mesh->get_vertex_position(index, &point);
                Matrix4x4<float> blended;
                blended.columns[3].w = 1.0f;
                for (auto const& influence : influences->influences) {
                    if (influence.bone == -1 || influence.weight <= 0.0f) {
                        break;
                    }
                    auto const& skin = state.bone_matrices[static_cast<std::size_t>(influence.bone)].skin;
                    for (std::size_t column = 0; column != 4; ++column) {
                        auto& target = blended.columns[column];
                        target.x = skin.rows[0][column] * influence.weight + target.x;
                        target.y = skin.rows[1][column] * influence.weight + target.y;
                        target.z = skin.rows[2][column] * influence.weight + target.z;
                    }
                }
                Vector3<float> transformed;
                transform_point_matrix4x4_dispatched(blended, point, transformed);
                state.vertices[index] = transformed;
            }
        }
        GraphTools::VectorGetVertexPosAt<std::vector<Vector3<float>>> const source(&state.vertices);
        OrientedBoundingBox box;
        GraphTools::fit_oriented_box(box, state.vertices.size(), source, nullptr);
        boxes.push_back(box);
        time += 0.1;
    } while (time <= end_time);
}
}
