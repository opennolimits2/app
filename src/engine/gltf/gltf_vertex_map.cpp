#include "engine/gltf/gltf_vertex_map.hpp"

#include "engine/gltf/accessor_exception.hpp"
#include "engine/gltf/gltf_vertex.hpp"
#include "engine/gltf/gltf_vertex_order.hpp"
#include "engine/gltf_conversion.hpp"
#include "engine/standard_mesh.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
namespace {
void normalize_influences(VertexSkinning& skinning) {
    auto sum = 0.0f + skinning.influences[0].weight;
    sum = sum + skinning.influences[1].weight;
    sum = sum + skinning.influences[2].weight;
    sum = sum + skinning.influences[3].weight;
    if (!(static_cast<double>(std::fabs(sum + -1.0f)) > 0.001) || !(sum >= 0x1p-22f)) {
        return;
    }
    skinning.influences[0].weight = skinning.influences[0].weight / sum;
    skinning.influences[1].weight = skinning.influences[1].weight / sum;
    skinning.influences[2].weight = skinning.influences[2].weight / sum;
    skinning.influences[3].weight = skinning.influences[3].weight / sum;
}
}

void gltf::GltfVertexMap::store_gltf_vertices(StandardMesh* mesh, bool skinned) const {
    auto const vertex_count = next_index;
    if (vertex_count >= INT32_MAX) {
        throw_accessor_exception("too many points");
    }
    mesh->resize_vertices(static_cast<std::int32_t>(vertex_count), false);
    mesh->clear_vertices();
    if (skinned) {
        mesh->resize_skinning_weights(static_cast<std::int32_t>(vertex_count), 0);
    }
    for (auto const& [key, index] : vertices) {
        auto* const slot = &mesh->vertices[index];
        slot->position = key.position;
        slot->normal = key.normal;
        slot->texture_coordinates[0] = {.x = key.texture_coordinates[0].x, .y = 1.0f - key.texture_coordinates[0].y};
        slot->texture_coordinates[1] = {.x = key.texture_coordinates[1].x, .y = 1.0f - key.texture_coordinates[1].y};
        slot->color = key.color_0.channels;
        if (key.has_second_color) {
            auto const second_color = key.color_1.channels;
            mesh->set_vertex_attribute(MeshAttributeType::packed_color, 0, static_cast<std::int32_t>(index), &second_color);
        }
        if (!skinned) {
            continue;
        }
        auto* const skinning_weights = mesh->skinning_weight_count != 0 ? mesh->skinning_weights.data() : nullptr;
        auto& skinning = skinning_weights[index];
        for (std::size_t influence = 0; influence < 4; ++influence) {
            auto const bone = key.influences[influence].bone;
            auto const weight = key.influences[influence].weight;
            skinning.influences[influence].weight = weight;
            skinning.influences[influence].bone = bone;
            if (weight <= 0.0f || bone < 0) {
                skinning.influences[influence].bone = -1;
                skinning.influences[influence].weight = 0.0f;
            }
        }
        skinning.sort_by_weight();
        normalize_influences(skinning);
    }
}
}

namespace engine::gltf {
namespace {
constexpr std::uint64_t MAXIMUM_VERTEX_INDEX = 0x7ffffffe;
}

std::int32_t GltfVertexMap::add_gltf_vertex(GltfVertex const& vertex) {
    auto const found = vertices.find(vertex);
    if (found != vertices.end()) {
        return found->second;
    }
    auto const index = next_index;
    if (index > MAXIMUM_VERTEX_INDEX) {
        throw_accessor_exception("too many points");
    }
    vertices.insert({vertex, static_cast<std::int32_t>(index)});
    next_index = index + 1;
    return static_cast<std::int32_t>(index);
}
}
