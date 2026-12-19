#pragma once

#include "engine/standard_mesh.hpp"
#include "engine/vector.hpp"

#include <cstdint>
#include <vector>

namespace engine {

struct InternalOptimizedCollisionMesh : MeshBase {
    InternalOptimizedCollisionMesh();
    ~InternalOptimizedCollisionMesh() override;
    std::int32_t get_vertex_count() const override;
    void get_vertex(std::int32_t index, Vertex* result) const override;
    void get_vertex_position(std::int32_t index, Vector3<float>* result) const override;
    FaceList* node_container() const override;

    std::vector<Vector3<float>> vertices;
    StandardFaceList faces;
};

}
