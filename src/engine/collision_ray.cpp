#include "engine/collision_ray.hpp"

#include "engine/intersection.hpp"
#include "engine/material.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace engine {
namespace {
constexpr double TRIANGLE_PLANE_EPSILON = 0x1p-22;
constexpr float INTERPOLATION_EPSILON = 0x1p-22f;

float component_at(Vector3<float> const& vector, std::size_t axis) {
    return std::array{vector.x, vector.y, vector.z}[axis];
}

bool is_outside_edge(double start_first, double start_second, double end_first, double end_second, double point_first, double point_second) {
    auto const edge_first = end_first - start_first;
    auto const edge_second = end_second - start_second;
    auto const length = std::sqrt(edge_first * edge_first + edge_second * edge_second);
    auto const direction_first = edge_second / length;
    auto const direction_second = -edge_first / length;
    auto const start_offset = direction_first * start_first + direction_second * start_second;
    auto const distance = direction_first * point_first + direction_second * point_second - start_offset;
    return distance > length * 0.00001;
}
}

template <typename Node>
bool CollisionNodeSet<Node>::intersect_collision_leaf(CollisionRayVisitor const* visitor, std::uint32_t leaf_index, Vector3<float> const* origin,
                                                      Vector3<float> const* direction) const {
    Triangle triangle;
    get_triangle(leaf_index, &triangle, context);
    Plane<float> plane;
    plane.set_from_points(triangle.vertices[0], triangle.vertices[1], triangle.vertices[2], true);
    auto const direction_dot = static_cast<double>(plane.normal.x * direction->x + plane.normal.y * direction->y + plane.normal.z * direction->z);
    if (!(std::fabs(direction_dot) > TRIANGLE_PLANE_EPSILON)) {
        return false;
    }
    auto const origin_dot = plane.normal.x * origin->x + plane.normal.y * origin->y + plane.normal.z * origin->z;
    auto const hit_time_double = static_cast<double>(-(plane.offset + origin_dot)) / direction_dot;
    if (!(hit_time_double >= 0.0)) {
        return false;
    }
    auto const hit_time = static_cast<float>(hit_time_double);
    auto const step_x = direction->x * hit_time;
    auto const step_y = direction->y * hit_time;
    auto const step_z = direction->z * hit_time;
    Vector3<float> const position = {.x = origin->x + step_x, .y = origin->y + step_y, .z = origin->z + step_z};
    if (!triangle_contains_point(triangle.vertices[0], triangle.vertices[1], triangle.vertices[2], position)) {
        return false;
    }
    auto mode = visitor->mode;
    return visitor->accepts_hit(leaf_index, &position, &plane.normal, &mode, visitor->context);
}

template <typename Node>
bool CollisionNodeSet<Node>::trace_collision_leaf(CollisionRayVisitor const* visitor, std::uint32_t leaf_index, Vector3<float> const* origin,
                                                  Vector3<float> const* direction, float* maximum_distance, Vector3<float>* hit_position,
                                                  Plane<float>* hit_plane, std::int32_t* hit_index) const {
    Triangle triangle;
    get_triangle(leaf_index, &triangle, context);
    auto const& first = triangle.vertices[0];
    auto const& second = triangle.vertices[1];
    auto const& third = triangle.vertices[2];
    auto const first_edge_x = static_cast<double>(second.x - first.x);
    auto const second_edge_x = static_cast<double>(third.x - first.x);
    auto const first_edge_y = static_cast<double>(second.y - first.y);
    auto const second_edge_y = static_cast<double>(third.y - first.y);
    auto const first_edge_z = static_cast<double>(second.z - first.z);
    auto const second_edge_z = static_cast<double>(third.z - first.z);
    auto const cross_x = first_edge_y * second_edge_z + second_edge_y * -first_edge_z;
    auto const cross_y = first_edge_z * second_edge_x + -first_edge_x * second_edge_z;
    auto const cross_z = first_edge_x * second_edge_y + second_edge_x * -first_edge_y;
    auto const length = std::sqrt(cross_x * cross_x + cross_y * cross_y + cross_z * cross_z);
    double normal_x = 1.0;
    double normal_y = 0.0;
    double normal_z = 0.0;
    if (length > negligible_magnitude<double>) {
        normal_x = cross_x / length;
        normal_y = cross_y / length;
        normal_z = cross_z / length;
    }
    auto const first_x = static_cast<double>(first.x);
    auto const first_y = static_cast<double>(first.y);
    auto const first_z = static_cast<double>(first.z);
    auto const planar_offset = normal_x * first_x + normal_y * first_y;
    auto const plane_distance = -normal_z * first_z - planar_offset;
    auto const direction_dot = normal_x * static_cast<double>(direction->x) + normal_y * static_cast<double>(direction->y) +
                               normal_z * static_cast<double>(direction->z);
    if (!(std::fabs(direction_dot) > TRIANGLE_PLANE_EPSILON)) {
        return false;
    }
    auto const plane_offset = normal_z * first_z + planar_offset;
    auto const origin_dot = normal_x * static_cast<double>(origin->x) + normal_y * static_cast<double>(origin->y) +
                            normal_z * static_cast<double>(origin->z);
    auto const hit_time_double = -(origin_dot - plane_offset) / direction_dot;
    if (!(hit_time_double >= 0.0)) {
        return false;
    }
    if (!(hit_time_double < static_cast<double>(*maximum_distance))) {
        return false;
    }
    auto const hit_time = static_cast<float>(hit_time_double);
    auto const step_x = direction->x * hit_time;
    auto const step_y = direction->y * hit_time;
    auto const step_z = direction->z * hit_time;
    Vector3<float> const position = {.x = origin->x + step_x, .y = origin->y + step_y, .z = origin->z + step_z};
    std::array<double, 4> const plane = {normal_x, normal_y, normal_z, plane_distance};
    if (!projected_point_in_triangle(&first, &second, &third, &position, plane.data())) {
        return false;
    }
    Vector3<float> const normal = {.x = static_cast<float>(normal_x), .y = static_cast<float>(normal_y), .z = static_cast<float>(normal_z)};
    auto mode = visitor->mode;
    if (!visitor->accepts_hit(leaf_index, &position, &normal, &mode, visitor->context)) {
        return false;
    }
    *maximum_distance = hit_time;
    *hit_position = position;
    *hit_plane = {.normal = normal, .offset = static_cast<float>(plane_distance)};
    *hit_index = static_cast<std::int32_t>(leaf_index);
    return true;
}

bool projected_point_in_triangle(Vector3<float> const* first, Vector3<float> const* second, Vector3<float> const* third,
                                 Vector3<float> const* point, double const* plane) {
    auto const normal_x = plane[0];
    auto const normal_y = plane[1];
    auto const normal_z = plane[2];
    auto const magnitude_x = std::fabs(static_cast<float>(normal_x));
    auto const magnitude_y = static_cast<float>(std::fabs(normal_y));
    auto const magnitude_z = std::fabs(static_cast<float>(normal_z));
    std::size_t first_axis;
    std::size_t second_axis;
    if (magnitude_x <= magnitude_y && magnitude_z <= magnitude_y) {
        first_axis = normal_y > 0.0 ? 2 : 0;
        second_axis = normal_y > 0.0 ? 0 : 2;
    } else if (magnitude_x >= magnitude_y && magnitude_x >= magnitude_z) {
        second_axis = normal_x > 0.0 ? 2 : 1;
        first_axis = normal_x > 0.0 ? 1 : 2;
    } else {
        first_axis = normal_z > 0.0 ? 0 : 1;
        second_axis = normal_z > 0.0 ? 1 : 0;
    }
    auto const point_first = static_cast<double>(component_at(*point, first_axis));
    auto const point_second = static_cast<double>(component_at(*point, second_axis));
    auto const first_first = static_cast<double>(component_at(*first, first_axis));
    auto const first_second = static_cast<double>(component_at(*first, second_axis));
    auto const second_first = static_cast<double>(component_at(*second, first_axis));
    auto const second_second = static_cast<double>(component_at(*second, second_axis));
    auto const third_first = static_cast<double>(component_at(*third, first_axis));
    auto const third_second = static_cast<double>(component_at(*third, second_axis));
    if (is_outside_edge(first_first, first_second, second_first, second_second, point_first, point_second)) {
        return false;
    }
    if (is_outside_edge(second_first, second_second, third_first, third_second, point_first, point_second)) {
        return false;
    }
    return !is_outside_edge(third_first, third_second, first_first, first_second, point_first, point_second);
}

bool interpolate_triangle_attributes(Vector3<float> const* first, Vector3<float> const* second, Vector3<float> const* third,
                                     Vector3<float> const* normal, Vector3<float> const* point, std::int32_t count, float const* first_values,
                                     float const* second_values, float const* third_values, float* result) {
    auto const magnitude_x = std::fabs(normal->x);
    auto const magnitude_y = std::fabs(normal->y);
    auto const magnitude_z = std::fabs(normal->z);
    std::size_t first_axis = 0;
    std::size_t second_axis = 1;
    if (magnitude_x >= magnitude_y && magnitude_x >= magnitude_z) {
        first_axis = 1;
        second_axis = 2;
    } else if (magnitude_y >= magnitude_x && magnitude_y >= magnitude_z) {
        second_axis = 2;
    }
    auto const point_first = component_at(*point, first_axis) - component_at(*first, first_axis);
    auto const point_second = component_at(*point, second_axis) - component_at(*first, second_axis);
    auto const third_first = component_at(*third, first_axis) - component_at(*second, first_axis);
    auto const third_second = component_at(*third, second_axis) - component_at(*second, second_axis);
    auto const second_first = component_at(*second, first_axis) - component_at(*first, first_axis);
    auto const second_second = component_at(*second, second_axis) - component_at(*first, second_axis);
    float second_weight;
    float first_weight;
    if (std::fabs(point_first) > INTERPOLATION_EPSILON) {
        auto const ratio = point_second / point_first;
        auto const determinant = ratio * third_first - third_second;
        if (std::fabs(determinant) < INTERPOLATION_EPSILON) {
            return false;
        }
        second_weight = (second_second - ratio * second_first) / determinant;
        first_weight = point_first / (third_first * second_weight + second_first);
    } else {
        if (!(std::fabs(point_second) > INTERPOLATION_EPSILON)) {
            for (std::int32_t index = 0; index < count; ++index) {
                result[index] = first_values[index];
            }
            return true;
        }
        auto const ratio = point_first / point_second;
        auto const determinant = ratio * third_second - third_first;
        if (std::fabs(determinant) < INTERPOLATION_EPSILON) {
            return false;
        }
        second_weight = (second_first - ratio * second_second) / determinant;
        first_weight = point_second / (third_second * second_weight + second_second);
    }
    auto const complement_first = 1.0f - first_weight;
    auto const complement_second = 1.0f - second_weight;
    for (std::int32_t index = 0; index < count; ++index) {
        result[index] = complement_first * first_values[index] +
                        first_weight * (complement_second * second_values[index] + second_weight * third_values[index]);
    }
    return true;
}

bool trace_ray_triangle(Vector3<float> const* origin, Vector3<float> const* direction, Vector3<float> const* first, Vector3<float> const* second,
                        Vector3<float> const* third, float* hit_time, Vector3<float>* hit_position, Plane<float>* hit_plane, float maximum_distance) {
    auto const first_edge_x = static_cast<double>(second->x - first->x);
    auto const second_edge_x = static_cast<double>(third->x - first->x);
    auto const first_edge_y = static_cast<double>(second->y - first->y);
    auto const second_edge_y = static_cast<double>(third->y - first->y);
    auto const first_edge_z = static_cast<double>(second->z - first->z);
    auto const second_edge_z = static_cast<double>(third->z - first->z);
    auto const cross_x = first_edge_y * second_edge_z + second_edge_y * -first_edge_z;
    auto const cross_y = first_edge_z * second_edge_x + -first_edge_x * second_edge_z;
    auto const cross_z = first_edge_x * second_edge_y + second_edge_x * -first_edge_y;
    auto const length = std::sqrt(cross_x * cross_x + cross_y * cross_y + cross_z * cross_z);
    double normal_x = 1.0;
    double normal_y = 0.0;
    double normal_z = 0.0;
    if (length > negligible_magnitude<double>) {
        normal_x = cross_x / length;
        normal_y = cross_y / length;
        normal_z = cross_z / length;
    }
    auto const first_x = static_cast<double>(first->x);
    auto const first_y = static_cast<double>(first->y);
    auto const first_z = static_cast<double>(first->z);
    auto const planar_offset = normal_x * first_x + normal_y * first_y;
    auto const plane_distance = -normal_z * first_z - planar_offset;
    auto const direction_dot = normal_x * static_cast<double>(direction->x) + normal_y * static_cast<double>(direction->y) +
                               normal_z * static_cast<double>(direction->z);
    if (!(std::fabs(direction_dot) > TRIANGLE_PLANE_EPSILON)) {
        return false;
    }
    auto const plane_offset = normal_z * first_z + planar_offset;
    auto const origin_dot = normal_x * static_cast<double>(origin->x) + normal_y * static_cast<double>(origin->y) +
                            normal_z * static_cast<double>(origin->z);
    auto const hit_time_double = -(origin_dot - plane_offset) / direction_dot;
    auto const time = static_cast<float>(hit_time_double);
    if (!(time >= 0.0f && time < maximum_distance)) {
        return false;
    }
    auto const step_x = direction->x * time;
    auto const step_y = direction->y * time;
    auto const step_z = direction->z * time;
    Vector3<float> const position = {.x = origin->x + step_x, .y = origin->y + step_y, .z = origin->z + step_z};
    std::array<double, 4> const plane = {normal_x, normal_y, normal_z, plane_distance};
    if (!projected_point_in_triangle(first, second, third, &position, plane.data())) {
        return false;
    }
    *hit_time = time;
    *hit_position = position;
    *hit_plane = {.normal = {.x = static_cast<float>(normal_x), .y = static_cast<float>(normal_y), .z = static_cast<float>(normal_z)},
                  .offset = static_cast<float>(plane_distance)};
    return true;
}

template <typename Node>
bool CollisionNodeSet<Node>::trace_collision_nodes(CollisionRayVisitor const* visitor, AxisAlignedBoundingBox const* bounds, std::uint32_t node_index,
                                                   Vector3<float> const* origin, Vector3<float> const* direction, float* maximum_distance,
                                                   Vector3<float>* hit_position, Plane<float>* hit_plane, std::int32_t* hit_index) const {
    auto const& node = nodes[node_index];
    auto result = false;
    if (!has_flag(node.flags, CollisionNodeFlag::first_leaf)) {
        auto const child = decode_child_bounds(*bounds, node.first_bounds, node.flags, collision_first_upper_bound_flags);
        if (child.ray_hits_within(*maximum_distance, origin, direction)) {
            result = trace_collision_nodes(visitor, &child, node.first_child, origin, direction, maximum_distance, hit_position,
                                           hit_plane, hit_index);
        }
    } else {
        result = trace_collision_leaf(visitor, node.first_child, origin, direction, maximum_distance, hit_position, hit_plane,
                                      hit_index);
    }
    if (has_flag(node.flags, CollisionNodeFlag::second_leaf)) {
        if (trace_collision_leaf(visitor, node.second_child, origin, direction, maximum_distance, hit_position, hit_plane,
                                 hit_index)) {
            result = true;
        }
        return result;
    }
    if (node.second_child == 0) {
        return result;
    }
    auto const child = decode_child_bounds(*bounds, node.second_bounds, node.flags, collision_second_upper_bound_flags);
    if (child.ray_hits_within(*maximum_distance, origin, direction)) {
        auto const further = trace_collision_nodes(visitor, &child, node.second_child, origin, direction, maximum_distance,
                                                   hit_position, hit_plane, hit_index);
        result = further || result;
    }
    return result;
}

template <typename Node>
bool CollisionNodeSet<Node>::intersect_collision_nodes(CollisionRayVisitor const* visitor, AxisAlignedBoundingBox const* bounds, std::uint32_t node_index,
                                                       Vector3<float> const* origin, Vector3<float> const* direction) const {
    auto const& node = nodes[node_index];
    if (!has_flag(node.flags, CollisionNodeFlag::first_leaf)) {
        auto const child = decode_child_bounds(*bounds, node.first_bounds, node.flags, collision_first_upper_bound_flags);
        if (child.ray_hits(origin, direction) &&
            intersect_collision_nodes(visitor, &child, node.first_child, origin, direction)) {
            return true;
        }
    } else if (intersect_collision_leaf(visitor, node.first_child, origin, direction)) {
        return true;
    }
    if (has_flag(node.flags, CollisionNodeFlag::second_leaf)) {
        return intersect_collision_leaf(visitor, node.second_child, origin, direction);
    }
    if (node.second_child == 0) {
        return false;
    }
    auto const child = decode_child_bounds(*bounds, node.second_bounds, node.flags, collision_second_upper_bound_flags);
    return child.ray_hits(origin, direction) &&
           intersect_collision_nodes(visitor, &child, node.second_child, origin, direction);
}

bool CollisionTree::intersect_ray(AcceptCollisionRayHit accepts_hit, SceneQueryMode const* mode, void* context, Vector3<float> const* origin,
                                  Vector3<float> const* direction) const {
    if (!compact.nodes.empty()) {
        if (!bounds.ray_hits(origin, direction)) {
            return false;
        }
        CollisionRayVisitor const visitor = {.accepts_hit = accepts_hit, .context = context, .mode = *mode};
        return compact.intersect_collision_nodes(&visitor, &bounds, 0, origin, direction);
    }
    if (wide.nodes.empty()) {
        return false;
    }
    if (!bounds.ray_hits(origin, direction)) {
        return false;
    }
    CollisionRayVisitor const visitor = {.accepts_hit = accepts_hit, .context = context, .mode = *mode};
    return wide.intersect_collision_nodes(&visitor, &bounds, 0, origin, direction);
}

bool CollisionTree::trace_ray(AcceptCollisionRayHit accepts_hit, SceneQueryMode const* mode, void* context, Vector3<float> const* origin,
                              Vector3<float> const* direction, float* maximum_distance, Vector3<float>* hit_position, Plane<float>* hit_plane,
                              std::int32_t* hit_index) const {
    if (!compact.nodes.empty()) {
        if (!bounds.ray_hits_within(*maximum_distance, origin, direction)) {
            return false;
        }
        CollisionRayVisitor const visitor = {.accepts_hit = accepts_hit, .context = context, .mode = *mode};
        return compact.trace_collision_nodes(&visitor, &bounds, 0, origin, direction, maximum_distance, hit_position,
                                     hit_plane, hit_index);
    }
    if (wide.nodes.empty()) {
        return false;
    }
    if (!bounds.ray_hits_within(*maximum_distance, origin, direction)) {
        return false;
    }
    CollisionRayVisitor const visitor = {.accepts_hit = accepts_hit, .context = context, .mode = *mode};
    return wide.trace_collision_nodes(&visitor, &bounds, 0, origin, direction, maximum_distance, hit_position, hit_plane,
                                 hit_index);
}
}
