#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/collision_mesh.hpp"
#include "engine/frustum.hpp"

#include <array>
#include <cstdint>

namespace engine {

template <typename Node>
bool CollisionNodeSet<Node>::visit_frustum_nodes(AxisAlignedBoundingBox const* bounds, std::uint32_t node_index, Frustum const* frustum) const {
    auto const& node = nodes[node_index];
    bool inside;
    if (!has_flag(node.flags, CollisionNodeFlag::first_leaf)) {
        auto const child = decode_child_bounds(*bounds, node.first_bounds, node.flags, collision_first_upper_bound_flags);
        if (child.inside_frustum(frustum, &inside) && visit_frustum_nodes(&child, node.first_child, frustum)) {
            return true;
        }
    } else {
        Triangle triangle;
        get_triangle(node.first_child, &triangle, context);
        if (triangle.clip_to_planes(frustum->planes.data(), nullptr, nullptr)) {
            return true;
        }
    }
    if (has_flag(node.flags, CollisionNodeFlag::second_leaf)) {
        Triangle triangle;
        get_triangle(node.second_child, &triangle, context);
        return triangle.clip_to_planes(frustum->planes.data(), nullptr, nullptr);
    }
    if (node.second_child == 0) {
        return false;
    }
    auto const child = decode_child_bounds(*bounds, node.second_bounds, node.flags, collision_second_upper_bound_flags);
    return child.inside_frustum(frustum, &inside) && visit_frustum_nodes(&child, node.second_child, frustum);
}

bool collision_tree_overlaps_frustum(CollisionTree const* tree, Frustum const* frustum) {
    if (!tree->compact.nodes.empty()) {
        return tree->compact.visit_frustum_nodes(&tree->bounds, 0, frustum);
    }
    if (!tree->wide.nodes.empty()) {
        return tree->wide.visit_frustum_nodes(&tree->bounds, 0, frustum);
    }
    return false;
}

}
