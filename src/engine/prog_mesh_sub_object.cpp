#include "engine/prog_mesh_object.hpp"

#include "engine/allege.hpp"
#include "engine/model.hpp"
#include "engine/moving_object.hpp"
#include "engine/render_object.hpp"
#include "engine/standard_mesh.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>

namespace engine {
ProgMeshSubObject::ProgMeshSubObject(RefObject* new_material, MeshBase* new_mesh)
    : mesh(new_mesh), material(IntrusivePointer<RefObject>::retained(new_material)) {}

ProgMeshSubObject::~ProgMeshSubObject() {
    source.reset();
    buffer_node.release_buffers();
}

void ProgMeshSubObject::index_faces() {
    std::map<std::int32_t, std::uint16_t> local_indices;
    for (auto& face : faces) {
        for (std::size_t corner = 0; corner != 3; ++corner) {
            auto const source_point = static_cast<std::int32_t>(face.source_points[corner]);
            auto const found = local_indices.find(source_point);
            if (found != local_indices.end()) {
                face.vertices[corner] = found->second;
                continue;
            }
            ASSERT(source_points.size() < UINT16_MAX);
            auto const local = static_cast<std::uint16_t>(source_points.size());
            local_indices.emplace(source_point, local);
            source_points.push_back(static_cast<std::uint32_t>(source_point));
            face.vertices[corner] = local;
        }
    }
}
}
