#include "engine/collision_mesh.hpp"

#include "engine/game_object.hpp"
#include "engine/triangle_sweep.hpp"

#include <cstdint>

namespace engine {
bool plane_overlaps_centered_box(Vector3<float> const* normal, Vector3<float> const* half_extents, float offset) {
    auto const lowest_x = normal->x > 0.0f ? -half_extents->x : half_extents->x;
    auto const lowest_y = normal->y > 0.0f ? -half_extents->y : half_extents->y;
    auto const lowest_z = normal->z > 0.0f ? -half_extents->z : half_extents->z;
    auto const lowest_yy = normal->y * lowest_y;
    auto const lowest_xy = normal->x * lowest_x + lowest_yy;
    auto const lowest_xyz = normal->z * lowest_z + lowest_xy;
    auto const lowest_distance = lowest_xyz + offset;
    if (lowest_distance > 0.0f) {
        return false;
    }
    auto const highest_z = normal->z > 0.0f ? half_extents->z : -half_extents->z;
    auto const highest_y = normal->y > 0.0f ? half_extents->y : -half_extents->y;
    auto const highest_x = normal->x > 0.0f ? half_extents->x : -half_extents->x;
    auto const highest_yy = normal->y * highest_y;
    auto const highest_xy = normal->x * highest_x + highest_yy;
    auto const highest_xyz = normal->z * highest_z + highest_xy;
    auto const highest_distance = highest_xyz + offset;
    return highest_distance >= 0.0f;
}

template <typename Node>
bool CollisionNodeSet<Node>::visit_overlap_nodes(AxisAlignedBoundingBox const* bounds, std::uint32_t node_index, OrientedBoundingBox const* box) const {
    auto const& node = nodes[node_index];
    if (!has_flag(node.flags, CollisionNodeFlag::first_leaf)) {
        auto const child = decode_child_bounds(*bounds, node.first_bounds, node.flags, collision_first_upper_bound_flags);
        if (box->intersects_axis_aligned_box(child) && visit_overlap_nodes(&child, node.first_child, box)) {
            return true;
        }
    } else {
        Triangle triangle;
        get_triangle(node.first_child, &triangle, context);
        if (box->overlaps_triangle(&triangle)) {
            return true;
        }
    }
    if (has_flag(node.flags, CollisionNodeFlag::second_leaf)) {
        Triangle triangle;
        get_triangle(node.second_child, &triangle, context);
        return box->overlaps_triangle(&triangle);
    }
    if (node.second_child == 0) {
        return false;
    }
    auto const child = decode_child_bounds(*bounds, node.second_bounds, node.flags, collision_second_upper_bound_flags);
    return box->intersects_axis_aligned_box(child) && visit_overlap_nodes(&child, node.second_child, box);
}

bool collision_tree_overlaps_box(CollisionTree const* tree, OrientedBoundingBox const* box) {
    if (!tree->compact.nodes.empty()) {
        return tree->compact.visit_overlap_nodes(&tree->bounds, 0, box);
    }
    if (!tree->wide.nodes.empty()) {
        return tree->wide.visit_overlap_nodes(&tree->bounds, 0, box);
    }
    return false;
}
}
