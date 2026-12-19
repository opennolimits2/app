#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/get_vertex_pos_at.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <cstddef>

namespace engine {
struct MeshBase;
}

namespace engine::GraphTools {
struct MeshGetVertexPosAt : GetVertexPosAt {
    MeshGetVertexPosAt(RefObject* source_mesh, Matrix4x3rm<float> const* matrix);
    ~MeshGetVertexPosAt() override;

    IntrusivePointer<MeshBase const> mesh;
    Matrix4x3rm<float> const* transform = nullptr;

    Vector3<float> vertex_position_at(std::size_t index) const override;
};
}
