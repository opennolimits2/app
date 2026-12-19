#include "engine/optimized_collision_mesh.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {

InternalOptimizedCollisionMesh::InternalOptimizedCollisionMesh() = default;

InternalOptimizedCollisionMesh::~InternalOptimizedCollisionMesh() = default;

void InternalOptimizedCollisionMesh::get_vertex(std::int32_t index, Vertex* result) const {
    result->clear();
    result->position = vertices[static_cast<std::size_t>(index)];
}

std::int32_t InternalOptimizedCollisionMesh::get_vertex_count() const {
    return static_cast<std::int32_t>(vertices.size());
}

void InternalOptimizedCollisionMesh::get_vertex_position(std::int32_t index, Vector3<float>* result) const {
    *result = vertices[static_cast<std::size_t>(index)];
}

FaceList* InternalOptimizedCollisionMesh::node_container() const {
    return const_cast<StandardFaceList*>(&faces);
}
}
