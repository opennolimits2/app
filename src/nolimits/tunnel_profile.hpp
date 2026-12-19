#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"

#include <cstdint>

namespace engine {
struct FilePath;
struct JobState;
struct Model;
}

namespace nolimits {
struct TunnelProfile {
    engine::IntrusivePointer<engine::StandardMesh> mesh;

    TunnelProfile() = default;
    TunnelProfile(engine::JobState* job_state, engine::FilePath const* path);
    TunnelProfile* assign(TunnelProfile const* other);
    void transform(engine::Vector3<float> const* scale, engine::Vector3<float> const* translation);
    std::int32_t point_count() const;
    engine::Vertex* point_at(std::int32_t index) const;
    engine::Vector3<float> bounds_size() const;
    void add_to_model(engine::Model* model);
};

void transform_tunnel_vertex(engine::Vertex* vertex, engine::Matrix4x3rm<float> const* matrix);
}
