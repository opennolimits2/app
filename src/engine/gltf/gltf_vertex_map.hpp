#pragma once

#include "engine/gltf/gltf_vertex.hpp"
#include "engine/gltf/gltf_vertex_order.hpp"

#include <cstdint>
#include <map>

namespace engine {
struct StandardMesh;
}

namespace engine::gltf {
struct GltfVertexMap {
    std::map<GltfVertex, std::int32_t, GltfVertexOrder> vertices;
    std::uint64_t next_index = 0;

    std::int32_t add_gltf_vertex(GltfVertex const& vertex);
    void store_gltf_vertices(StandardMesh* mesh, bool skinned) const;
};
}
