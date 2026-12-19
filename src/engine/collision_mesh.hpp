#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/flags.hpp"
#include "engine/frustum.hpp"
#include "engine/matrix.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/scene_query.hpp"
#include "engine/triangle_sweep.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

struct CollisionBox;
struct MeshBase;

struct TriangleBoundsRecord {
    Vector3<float> minimum;
    Vector3<float> maximum;
    Vector3<float> centroid;
};

enum class CollisionNodeFlag : std::uint8_t {
    first_leaf = 0x1,
    second_leaf = 0x2,
    first_upper_bound_x = 0x4,
    first_upper_bound_y = 0x8,
    first_upper_bound_z = 0x10,
    second_upper_bound_x = 0x20,
    second_upper_bound_y = 0x40,
    second_upper_bound_z = 0x80,
};
}

template <>
inline constexpr bool is_flag_enum<engine::CollisionNodeFlag> = true;

namespace engine {
struct CompactCollisionNode {
    std::uint16_t first_child;
    std::uint16_t second_child;
    std::array<std::uint8_t, 3> first_bounds;
    std::array<std::uint8_t, 3> second_bounds;
    CollisionNodeFlag flags;
};

struct WideCollisionNode {
    std::uint32_t first_child;
    std::uint32_t second_child;
    std::array<std::uint8_t, 3> first_bounds;
    std::array<std::uint8_t, 3> second_bounds;
    CollisionNodeFlag flags;
};

constexpr std::uint32_t reflection_masked_flag = 0x400;

using AcceptCollisionPart = bool (*)(std::uint32_t part_index, SceneQueryMode const* mode, void* context);
using AcceptCollisionRayHit = bool (*)(std::uint32_t triangle_index, Vector3<float> const* hit_position, Vector3<float> const* normal,
                                       SceneQueryMode const* mode, void* context);
using GetCollisionTriangle = void (*)(std::uint32_t index, Triangle* triangle, void* context);

struct CollisionNodeVisitor {
    AcceptCollisionPart accepts_part;
    void* context;
    SceneQueryMode mode;
};

struct CollisionRayVisitor;

template <typename Node>
struct CollisionNodeSet {
    std::vector<Node> nodes;
    GetCollisionTriangle get_triangle = nullptr;
    void* context = nullptr;

    bool visit_collision_leaf(CollisionNodeVisitor const* visitor, Matrix4x3rm<float> const* world, CollisionBox const* box, std::uint32_t index,
                              Vector3<float> const* direction, SceneQuery* query) const;
    bool visit_collision_nodes(CollisionNodeVisitor const* visitor, AxisAlignedBoundingBox const* bounds, Matrix4x3rm<float> const* world,
                               std::uint32_t node_index, CollisionBox const* box, Vector3<float> const* direction, SceneQuery* query) const;
    bool visit_aligned_collision_leaf(CollisionNodeVisitor const* visitor, Matrix4x3rm<float> const* world, std::uint32_t index, AlignedSweep const* sweep,
                                      SceneQuery* query) const;
    bool visit_aligned_collision_nodes(CollisionNodeVisitor const* visitor, AxisAlignedBoundingBox const* bounds, Matrix4x3rm<float> const* world,
                                       std::uint32_t node_index, AlignedSweep const* sweep, SceneQuery* query) const;
    bool intersect_collision_leaf(CollisionRayVisitor const* visitor, std::uint32_t leaf_index, Vector3<float> const* origin,
                                  Vector3<float> const* direction) const;
    bool trace_collision_leaf(CollisionRayVisitor const* visitor, std::uint32_t leaf_index, Vector3<float> const* origin, Vector3<float> const* direction,
                              float* maximum_distance, Vector3<float>* hit_position, Plane<float>* hit_plane, std::int32_t* hit_index) const;
    bool trace_collision_nodes(CollisionRayVisitor const* visitor, AxisAlignedBoundingBox const* bounds, std::uint32_t node_index,
                               Vector3<float> const* origin, Vector3<float> const* direction, float* maximum_distance, Vector3<float>* hit_position,
                               Plane<float>* hit_plane, std::int32_t* hit_index) const;
    bool intersect_collision_nodes(CollisionRayVisitor const* visitor, AxisAlignedBoundingBox const* bounds, std::uint32_t node_index,
                                   Vector3<float> const* origin, Vector3<float> const* direction) const;
    bool visit_frustum_nodes(AxisAlignedBoundingBox const* bounds, std::uint32_t node_index, Frustum const* frustum) const;
    bool visit_overlap_nodes(AxisAlignedBoundingBox const* bounds, std::uint32_t node_index, OrientedBoundingBox const* box) const;

private:
    static bool child_bounds_hit(AxisAlignedBoundingBox const& child, Matrix4x3rm<float> const* world, OrientedBoundingBox const* box,
                                 Vector3<float> const* direction, SceneQuery const* query);
    static bool aligned_child_bounds_hit(AxisAlignedBoundingBox const& child, Matrix4x3rm<float> const* world, AlignedSweep const* sweep,
                                         SceneQuery const* query);
};

struct CollisionTree {
    CollisionNodeSet<CompactCollisionNode> compact;
    CollisionNodeSet<WideCollisionNode> wide;
    AxisAlignedBoundingBox bounds = {};

    void clear();
    void build(std::int32_t triangle_count, GetCollisionTriangle get_triangle, void* context);
    void build_compact_triangle_tree(std::uint16_t count, Vector3<float> const* extent, TriangleBoundsRecord const* records);
    void build_wide_triangle_tree(std::uint32_t count, Vector3<float> const* extent, TriangleBoundsRecord const* records);
    bool traverse(AcceptCollisionPart accepts_part, void* context, Matrix4x3rm<float> const* world, CollisionBox const* box,
                  Vector3<float> const* direction, SceneQuery* query) const;
    bool traverse_aligned(AcceptCollisionPart accepts_part, void* context, Matrix4x3rm<float> const* world, AlignedSweep const* sweep,
                          SceneQuery* query) const;
    bool intersect_ray(AcceptCollisionRayHit accepts_hit, SceneQueryMode const* mode, void* context, Vector3<float> const* origin,
                       Vector3<float> const* direction) const;
    bool trace_ray(AcceptCollisionRayHit accepts_hit, SceneQueryMode const* mode, void* context, Vector3<float> const* origin, Vector3<float> const* direction,
                   float* maximum_distance, Vector3<float>* hit_position, Plane<float>* hit_plane, std::int32_t* hit_index) const;
};

inline constexpr std::array<CollisionNodeFlag, 3> collision_first_upper_bound_flags = {
    CollisionNodeFlag::first_upper_bound_x, CollisionNodeFlag::first_upper_bound_y, CollisionNodeFlag::first_upper_bound_z};
inline constexpr std::array<CollisionNodeFlag, 3> collision_second_upper_bound_flags = {
    CollisionNodeFlag::second_upper_bound_x, CollisionNodeFlag::second_upper_bound_y, CollisionNodeFlag::second_upper_bound_z};

AxisAlignedBoundingBox decode_child_bounds(AxisAlignedBoundingBox const& bounds, std::array<std::uint8_t, 3> const& quantized, CollisionNodeFlag flags,
                                           std::array<CollisionNodeFlag, 3> const& upper_bound_flags);

bool plane_overlaps_centered_box(Vector3<float> const* normal, Vector3<float> const* half_extents, float offset);

bool collision_tree_overlaps_box(CollisionTree const* tree, OrientedBoundingBox const* box);

bool collision_tree_overlaps_frustum(CollisionTree const* tree, Frustum const* frustum);


}
