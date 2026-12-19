#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/entity.hpp"
#include "engine/get_vertex_pos_at.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/section.hpp"
#include "nolimits/various_types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
struct StandardMesh;
}

namespace nolimits {
struct TunnelProfile;

struct TunnelConvexIntersector : engine::RefObject {
    struct MyGetVertexPositionAt;

    TunnelConvexIntersector(TunnelProfile const* profile, TunnelProfile const* cutout, std::int32_t identifier,
                              engine::Vector3<float> const* axis_start, engine::Vector3<float> const* axis_end, float start_distance,
                              float end_distance, float total_distance, TunnelType type);
    ~TunnelConvexIntersector() override;

    std::vector<engine::Plane<float>> planes;
    std::vector<engine::Vector3<float>> vertices;
    std::vector<TunnelTriangle> triangles;
    engine::Vector4<float> bounding_sphere;
    engine::AxisAlignedBoundingBox bounds;
    std::int32_t identifier = 0;
    float start_distance = 0;
    float end_distance = 0;
    float total_distance = 0;
    engine::Vector3<float> axis_start;
    engine::Vector3<float> axis_direction;
    TunnelType type = TunnelType::none;
    bool reaches_below_origin = false;

    bool contains(engine::Vector3<float> const& point, float& distance, float& remaining_distance) const;
    bool reaches_triangle(engine::Vector3<float> const& first, engine::Vector3<float> const& second, engine::Vector3<float> const& third) const;

private:
    static std::array<std::int32_t, 3> mesh_triangle_indices(engine::StandardMesh* mesh, std::int32_t index);
    static engine::Vector3<float> mesh_vertex_position(engine::StandardMesh* mesh, std::int32_t index);
};

struct TunnelConvexIntersector::MyGetVertexPositionAt : engine::GraphTools::GetVertexPosAt {
    explicit MyGetVertexPositionAt(TunnelConvexIntersector const* intersector) : intersector(intersector) {}

    TunnelConvexIntersector const* intersector = nullptr;

    engine::Vector3<float> vertex_position_at(std::size_t index) const override;
};
}
