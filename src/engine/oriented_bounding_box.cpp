#include "engine/oriented_bounding_box.hpp"

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/collision_mesh.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/engine.hpp"
#include "engine/frustum.hpp"
#include "engine/game_object.hpp"
#include "engine/get_vertex_pos_at.hpp"
#include "engine/graph_tools.hpp"
#include "engine/intersection.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/obb_intersection_object.hpp"
#include "engine/triangle_sweep.hpp"
#include "engine/video_stream.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace engine {
float OrientedBoundingBox::rotate_and_normalize(Matrix4x3rm<float> const& matrix, Vector3<float> const& axis, Vector3<float>& result) {
    auto const rotated = matrix.rotate_vector(axis);
    auto const rotated_length = length(rotated);
    if (rotated_length < small_magnitude_bound) {
        result = {};
        return 0;
    }
    result = rotated * (1.0f / rotated_length);
    return rotated_length;
}

namespace {
bool is_uniform(Vector3<float> const& scale) {
    return !(std::fabs(scale.x - scale.y) > small_magnitude_bound) && !(std::fabs(scale.x - scale.z) > small_magnitude_bound) &&
           !(std::fabs(scale.y - scale.z) > small_magnitude_bound);
}
}

void OrientedBoundingBox::merge(OrientedBoundingBox const& other) {
    if (&other == this) {
        return;
    }
    if (!(half_extents.x != 0.0f || half_extents.y != 0.0f || half_extents.z != 0.0f)) {
        *this = other;
        return;
    }
    if (!(other.half_extents.x != 0.0f || other.half_extents.y != 0.0f || other.half_extents.z != 0.0f)) {
        return;
    }
    if (other.is_inside_box(*this)) {
        return;
    }
    if (is_inside_box(other)) {
        *this = other;
        return;
    }
    AxisAlignedBoundingBox other_box;
    other_box.set_from_oriented_box(other);
    AxisAlignedBoundingBox own_box;
    own_box.set_from_oriented_box(*this);
    own_box.merge(other_box);
    center = own_box.center;
    half_extents = own_box.half_extents;
    axes = {{{.x = 1.0f, .y = 0.0f, .z = 0.0f}, {.x = 0.0f, .y = 1.0f, .z = 0.0f}, {.x = 0.0f, .y = 0.0f, .z = 1.0f}}};
}

void OrientedBoundingBox::compute_corners(std::array<Vector3<float>, 8>& corners) const {
    auto const first = axes[0] * half_extents.x;
    auto const second = axes[1] * half_extents.y;
    auto const third = axes[2] * half_extents.z;
    auto const lower = center - first;
    auto const upper = first + center;
    auto const sum = second + third;
    auto const difference = second - third;
    corners = {
        lower - sum, upper - sum, difference + lower, difference + upper, lower - difference, upper - difference, sum + lower, sum + upper,
    };
}

OrientedBoundingBox OrientedBoundingBox::transformed(Matrix4x3rm<float> const& matrix) const {
    Vector3<float> scale;
    GraphTools::get_scale(matrix, scale);
    OrientedBoundingBox result;
    if (is_uniform(scale)) {
        Vector3<float> moved_center;
        transform_point_matrix4x3rm_dispatched(matrix, center, moved_center);
        result.center = moved_center;
        result.half_extents.x = rotate_and_normalize(matrix, axes[0], result.axes[0]) * half_extents.x;
        result.half_extents.y = rotate_and_normalize(matrix, axes[1], result.axes[1]) * half_extents.y;
        result.half_extents.z = rotate_and_normalize(matrix, axes[2], result.axes[2]) * half_extents.z;
        return result;
    }
    GraphTools::CornerArray corners;
    compute_corners(corners);
    for (auto& corner : corners) {
        Vector3<float> moved;
        transform_point_matrix4x3rm_dispatched(matrix, corner, moved);
        corner = moved;
    }
    GraphTools::VectorGetVertexPosAt<GraphTools::CornerArray> const source(&corners);
    GraphTools::fit_oriented_box(result, corners.size(), source, nullptr);
    return result;
}

std::int32_t OrientedBoundingBox::side_of_plane(Plane<float> const& plane) const {
    auto const& normal = plane.normal;
    auto const first = std::fabs(normal.x * axes[0].x + normal.y * axes[0].y + normal.z * axes[0].z);
    auto const second = std::fabs(normal.x * axes[1].x + normal.y * axes[1].y + normal.z * axes[1].z);
    auto const third = std::fabs(normal.x * axes[2].x + normal.y * axes[2].y + normal.z * axes[2].z);
    auto const partial = half_extents.x * first + half_extents.y * second;
    auto const radius = half_extents.z * third + partial;
    auto const negative_radius = -half_extents.z * third - partial;
    auto const distance = plane.offset + (normal.x * center.x + normal.y * center.y + normal.z * center.z);
    if (distance < negative_radius) {
        return -1;
    }
    return distance > radius ? 1 : 0;
}

bool OrientedBoundingBox::is_inside_box(OrientedBoundingBox const& outer) const {
    std::array<Vector3<float>, 8> corners;
    compute_corners(corners);
    for (auto const& corner : corners) {
        if (outer.squared_distance_to(corner) > 0.0f) {
            return false;
        }
    }
    return true;
}

namespace {
constexpr float PARALLEL_AXIS_THRESHOLD = 0.99999976f;

struct CrossGroup {
    std::size_t limit_first;
    std::size_t limit_second;
    std::size_t projection_first;
    std::size_t projection_second;
    std::size_t reach_axis;
};

constexpr std::array<CrossGroup, 3> CROSS_GROUPS = {{
    {.limit_first = 1, .limit_second = 2, .projection_first = 2, .projection_second = 1, .reach_axis = 0},
    {.limit_first = 0, .limit_second = 2, .projection_first = 0, .projection_second = 2, .reach_axis = 1},
    {.limit_first = 0, .limit_second = 1, .projection_first = 1, .projection_second = 0, .reach_axis = 2},
}};

float cross_reach(std::array<float, 3> const& reach, std::array<float, 3> const& magnitude, std::size_t world_axis) {
    if (world_axis == 0) {
        return reach[1] * magnitude[2] + reach[2] * magnitude[1];
    }
    if (world_axis == 1) {
        return reach[0] * magnitude[2] + reach[2] * magnitude[0];
    }
    return reach[0] * magnitude[1] + reach[1] * magnitude[0];
}
}

bool OrientedBoundingBox::sweep_hits_axis_aligned(Vector3<float> const* direction, AxisAlignedBoundingBox const* target, float maximum_distance) const {
    std::array const offset = {target->center.x - center.x, target->center.y - center.y, target->center.z - center.z};
    auto const half = component_array(half_extents);
    auto const reach = component_array(target->half_extents);
    auto const motion = component_array(*direction);
    std::array const box_axes = {component_array(axes[0]), component_array(axes[1]), component_array(axes[2])};
    std::array<std::array<float, 3>, 3> magnitudes;
    auto parallel = false;
    for (std::size_t axis = 0; axis < 3; ++axis) {
        for (std::size_t component = 0; component < 3; ++component) {
            magnitudes[axis][component] = std::fabs(box_axes[axis][component]);
            parallel = parallel || magnitudes[axis][component] > PARALLEL_AXIS_THRESHOLD;
        }
    }
    std::array<float, 3> projections;
    std::array<float, 3> reaches;
    std::array<float, 3> speeds;
    for (std::size_t axis = 0; axis < 3; ++axis) {
        auto const& a = box_axes[axis];
        auto const& m = magnitudes[axis];
        projections[axis] = a[0] * offset[0] + offset[1] * a[1] + a[2] * offset[2];
        reaches[axis] = reach[0] * m[0] + reach[1] * m[1] + reach[2] * m[2];
        if (axis == 0) {
            speeds[axis] = -a[0] * motion[0] + a[1] * -motion[1] + -a[2] * motion[2];
        } else {
            speeds[axis] = a[0] * -motion[0] + a[1] * -motion[1] + a[2] * -motion[2];
        }
    }
    float entry_time = 0;
    float exit_time = std::numeric_limits<float>::max();
    for (std::size_t axis = 0; axis < 3; ++axis) {
        if (axis_interval_rejects(&entry_time, &exit_time, -half[axis], half[axis], projections[axis] - reaches[axis], projections[axis] + reaches[axis],
                                  speeds[axis], maximum_distance)) {
            return false;
        }
    }
    for (std::size_t world_axis = 0; world_axis < 3; ++world_axis) {
        auto const inner = half[0] * magnitudes[0][world_axis] + half[1] * magnitudes[1][world_axis];
        auto const high_limit = half[2] * magnitudes[2][world_axis] + inner;
        auto const low_limit = -half[2] * magnitudes[2][world_axis] - inner;
        if (axis_interval_rejects(&entry_time, &exit_time, low_limit, high_limit, offset[world_axis] - reach[world_axis],
                                  offset[world_axis] + reach[world_axis], -motion[world_axis], maximum_distance)) {
            return false;
        }
    }
    if (parallel) {
        return true;
    }
    for (std::size_t group_index = 0; group_index < CROSS_GROUPS.size(); ++group_index) {
        auto const& group = CROSS_GROUPS[group_index];
        for (std::size_t world_axis = 0; world_axis < 3; ++world_axis) {
            auto const inner = half[group.limit_second] * magnitudes[group.limit_first][world_axis];
            auto const high_limit = half[group.limit_first] * magnitudes[group.limit_second][world_axis] + inner;
            auto const low_limit = -half[group.limit_first] * magnitudes[group.limit_second][world_axis] - inner;
            auto const projection = projections[group.projection_first] * box_axes[group.projection_second][world_axis] +
                                    box_axes[group.projection_first][world_axis] * -projections[group.projection_second];
            auto const speed = speeds[group.projection_first] * box_axes[group.projection_second][world_axis] +
                               box_axes[group.projection_first][world_axis] * -speeds[group.projection_second];
            auto const extent = cross_reach(reach, magnitudes[group.reach_axis], world_axis);
            auto const rejected = axis_interval_rejects(&entry_time, &exit_time, low_limit, high_limit, projection - extent, projection + extent,
                                                        speed, maximum_distance);
            if (rejected) {
                return false;
            }
        }
    }
    return true;
}

bool OrientedBoundingBox::sweep_hits_oriented(Vector3<float> const* direction, OrientedBoundingBox const* other, Vector3<float> const* other_direction,
                                              float maximum_distance) const {
    std::array const offset = {other->center.x - center.x, other->center.y - center.y, other->center.z - center.z};
    std::array const relative_motion = {other_direction->x - direction->x, other_direction->y - direction->y, other_direction->z - direction->z};
    auto const half = component_array(half_extents);
    auto const other_half = component_array(other->half_extents);
    std::array const axes = {component_array(this->axes[0]), component_array(this->axes[1]), component_array(this->axes[2])};
    std::array const other_axes = {component_array(other->axes[0]), component_array(other->axes[1]), component_array(other->axes[2])};
    std::array<std::array<float, 3>, 3> rotation;
    std::array<std::array<float, 3>, 3> magnitudes;
    std::array<float, 3> projections;
    std::array<float, 3> speeds;
    std::array<float, 3> other_projections;
    std::array<float, 3> other_speeds;
    auto parallel = false;
    for (std::size_t axis = 0; axis < 3; ++axis) {
        auto const& a = axes[axis];
        for (std::size_t other_axis = 0; other_axis < 3; ++other_axis) {
            auto const& b = other_axes[other_axis];
            rotation[axis][other_axis] = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
            magnitudes[axis][other_axis] = std::fabs(rotation[axis][other_axis]);
            parallel = parallel || magnitudes[axis][other_axis] > PARALLEL_AXIS_THRESHOLD;
        }
        projections[axis] = a[0] * offset[0] + offset[1] * a[1] + a[2] * offset[2];
        speeds[axis] = a[0] * relative_motion[0] + relative_motion[1] * a[1] + a[2] * relative_motion[2];
    }
    for (std::size_t other_axis = 0; other_axis < 3; ++other_axis) {
        auto const& b = other_axes[other_axis];
        other_projections[other_axis] = b[0] * offset[0] + offset[1] * b[1] + b[2] * offset[2];
        other_speeds[other_axis] = relative_motion[0] * b[0] + relative_motion[1] * b[1] + relative_motion[2] * b[2];
    }
    float entry_time = 0;
    float exit_time = std::numeric_limits<float>::max();
    for (std::size_t axis = 0; axis < 3; ++axis) {
        auto const& m = magnitudes[axis];
        auto const reach = other_half[0] * m[0] + other_half[1] * m[1] + other_half[2] * m[2];
        if (axis_interval_rejects(&entry_time, &exit_time, -half[axis], half[axis], projections[axis] - reach, projections[axis] + reach,
                                  speeds[axis], maximum_distance)) {
            return false;
        }
    }
    for (std::size_t other_axis = 0; other_axis < 3; ++other_axis) {
        auto const inner = half[0] * magnitudes[0][other_axis] + half[1] * magnitudes[1][other_axis];
        auto const high_limit = half[2] * magnitudes[2][other_axis] + inner;
        auto const low_limit = -half[2] * magnitudes[2][other_axis] - inner;
        if (axis_interval_rejects(&entry_time, &exit_time, low_limit, high_limit, other_projections[other_axis] - other_half[other_axis],
                                  other_projections[other_axis] + other_half[other_axis], other_speeds[other_axis], maximum_distance)) {
            return false;
        }
    }
    if (parallel) {
        return true;
    }
    for (std::size_t group_index = 0; group_index < CROSS_GROUPS.size(); ++group_index) {
        auto const& group = CROSS_GROUPS[group_index];
        for (std::size_t other_axis = 0; other_axis < 3; ++other_axis) {
            auto const inner = half[group.limit_second] * magnitudes[group.limit_first][other_axis];
            auto const high_limit = half[group.limit_first] * magnitudes[group.limit_second][other_axis] + inner;
            auto const low_limit = -half[group.limit_first] * magnitudes[group.limit_second][other_axis] - inner;
            auto const projection = projections[group.projection_first] * rotation[group.projection_second][other_axis] +
                                    rotation[group.projection_first][other_axis] * -projections[group.projection_second];
            auto const speed = speeds[group.projection_first] * rotation[group.projection_second][other_axis] +
                               rotation[group.projection_first][other_axis] * -speeds[group.projection_second];
            auto const extent = cross_reach(other_half, magnitudes[group.reach_axis], other_axis);
            if (axis_interval_rejects(&entry_time, &exit_time, low_limit, high_limit, projection - extent, projection + extent, speed,
                                      maximum_distance)) {
                return false;
            }
        }
    }
    return true;
}

namespace {
struct ProjectedRange {
    float lowest;
    float highest;
};

ProjectedRange projection_range(float first, float second, float third) {
    auto lowest = first < second ? first : second;
    auto highest = second < first ? first : second;
    lowest = lowest > third ? third : lowest;
    highest = highest < third ? third : highest;
    return {.lowest = lowest, .highest = highest};
}
}

bool OrientedBoundingBox::overlaps_triangle(Triangle const* triangle) const {
    Matrix4x4<float> world;
    world.columns[0] = {.x = axes[0].x, .y = axes[1].x, .z = axes[2].x, .w = 0.0f};
    world.columns[1] = {.x = axes[0].y, .y = axes[1].y, .z = axes[2].y, .w = 0.0f};
    world.columns[2] = {.x = axes[0].z, .y = axes[1].z, .z = axes[2].z, .w = 0.0f};
    world.columns[3] = {.x = center.x, .y = center.y, .z = center.z, .w = 1.0f};
    world.invert_rigid();
    Vector3<float> first;
    Vector3<float> second;
    Vector3<float> third;
    transform_point_matrix4x4_dispatched(world, triangle->vertices[0], first);
    transform_point_matrix4x4_dispatched(world, triangle->vertices[1], second);
    transform_point_matrix4x4_dispatched(world, triangle->vertices[2], third);
    auto const half_x = half_extents.x;
    auto const half_y = half_extents.y;
    auto const half_z = half_extents.z;
    auto const x_range = projection_range(second.x, first.x, third.x);
    if (x_range.lowest > half_x || x_range.highest < -half_x) {
        return false;
    }
    auto const y_range = projection_range(second.y, first.y, third.y);
    if (y_range.lowest > half_y) {
        return false;
    }
    if (y_range.highest < -half_y) {
        return false;
    }
    auto const z_range = projection_range(second.z, first.z, third.z);
    if (z_range.lowest > half_z) {
        return false;
    }
    if (z_range.highest < -half_z) {
        return false;
    }
    Vector3<float> const first_edge = {.x = second.x - first.x, .y = second.y - first.y, .z = second.z - first.z};
    Vector3<float> const second_edge = {.x = third.x - second.x, .y = third.y - second.y, .z = third.z - second.z};
    Vector3<float> normal;
    cross_dispatched(first_edge, second_edge, normal);
    auto const negative_normal_y = -normal.y;
    auto const first_term = first.y * negative_normal_y;
    auto const second_term = first_term - normal.x * first.x;
    auto const offset = second_term - normal.z * first.z;
    if (!plane_overlaps_centered_box(&normal, &half_extents, offset)) {
        return false;
    }

    auto const first_ex = first_edge.x;
    auto const first_ey = first_edge.y;
    auto const first_ez = first_edge.z;
    auto const abs_first_ey = std::fabs(first_ey);
    auto const abs_first_ez = std::fabs(first_ez);

    {
        auto const negative_ey = -first_ey;
        auto const term = first.z * negative_ey;
        auto const projected_first = first_ez * first.y + term;
        auto const other = third.z * negative_ey;
        auto const projected_third = first_ez * third.y + other;
        auto const highest = projected_first > projected_third ? projected_first : projected_third;
        auto const lowest = projected_first > projected_third ? projected_third : projected_first;
        auto const extent = abs_first_ey * half_z;
        auto const radius = abs_first_ez * half_y + extent;
        if (lowest > radius) {
            return false;
        }
        auto const negative_radius = -abs_first_ez * half_y - extent;
        if (highest < negative_radius) {
            return false;
        }
    }
    auto const abs_first_ex = std::fabs(first_ex);
    {
        auto const negative_ez = -first_ez;
        auto const term = first.x * negative_ez;
        auto const projected_first = first_ex * first.z + term;
        auto const other = third.x * negative_ez;
        auto const projected_third = first_ex * third.z + other;
        auto const highest = projected_first > projected_third ? projected_first : projected_third;
        auto const lowest = projected_first > projected_third ? projected_third : projected_first;
        auto const extent = half_z * abs_first_ex;
        auto const radius = abs_first_ez * half_x + extent;
        if (lowest > radius) {
            return false;
        }
        auto const negative_radius = -abs_first_ez * half_x - extent;
        if (highest < negative_radius) {
            return false;
        }
    }
    {
        auto const negative_ex = -first_ex;
        auto const term = second.y * negative_ex;
        auto const projected_second = first_ey * second.x + term;
        auto const other = third.y * negative_ex;
        auto const projected_third = first_ey * third.x + other;
        auto const highest = projected_second > projected_third ? projected_second : projected_third;
        auto const lowest = projected_second > projected_third ? projected_third : projected_second;
        auto const extent = half_y * abs_first_ex;
        auto const radius = abs_first_ey * half_x + extent;
        if (lowest > radius) {
            return false;
        }
        auto const negative_radius = -abs_first_ey * half_x - extent;
        if (highest < negative_radius) {
            return false;
        }
    }

    auto const second_ex = second_edge.x;
    auto const second_ey = second_edge.y;
    auto const second_ez = second_edge.z;
    auto const abs_second_ey = std::fabs(second_ey);
    auto const abs_second_ez = std::fabs(second_ez);
    {
        auto const negative_ey = -second_ey;
        auto const term = first.z * negative_ey;
        auto const projected_first = second_ez * first.y + term;
        auto const other = third.z * negative_ey;
        auto const projected_third = second_ez * third.y + other;
        auto const highest = projected_first > projected_third ? projected_first : projected_third;
        auto const lowest = projected_first > projected_third ? projected_third : projected_first;
        auto const extent = half_z * abs_second_ey;
        auto const radius = abs_second_ez * half_y + extent;
        if (lowest > radius) {
            return false;
        }
        auto const negative_radius = -abs_second_ez * half_y - extent;
        if (highest < negative_radius) {
            return false;
        }
    }
    auto const abs_second_ex = std::fabs(second_ex);
    {
        auto const negative_ez = -second_ez;
        auto const term = first.x * negative_ez;
        auto const projected_first = second_ex * first.z + term;
        auto const other = third.x * negative_ez;
        auto const projected_third = second_ex * third.z + other;
        auto const highest = projected_first > projected_third ? projected_first : projected_third;
        auto const lowest = projected_first > projected_third ? projected_third : projected_first;
        auto const extent = half_z * abs_second_ex;
        auto const radius = abs_second_ez * half_x + extent;
        if (lowest > radius) {
            return false;
        }
        auto const negative_radius = -abs_second_ez * half_x - extent;
        if (highest < negative_radius) {
            return false;
        }
    }
    {
        auto const negative_ex = -second_ex;
        auto const term = first.y * negative_ex;
        auto const projected_first = second_ey * first.x + term;
        auto const other = second.y * negative_ex;
        auto const projected_second = second_ey * second.x + other;
        auto const highest = projected_first > projected_second ? projected_first : projected_second;
        auto const lowest = projected_first > projected_second ? projected_second : projected_first;
        auto const extent = half_y * abs_second_ex;
        auto const radius = abs_second_ey * half_x + extent;
        if (lowest > radius) {
            return false;
        }
        auto const negative_radius = -abs_second_ey * half_x - extent;
        if (highest < negative_radius) {
            return false;
        }
    }

    auto const third_ey = first.y - third.y;
    auto const third_ez = first.z - third.z;
    auto const abs_third_ey = std::fabs(first.y - third.y);
    auto const abs_third_ez = std::fabs(first.z - third.z);
    {
        auto const negative_ey = -third_ey;
        auto const term = first.z * negative_ey;
        auto const projected_first = third_ez * first.y + term;
        auto const other = second.z * negative_ey;
        auto const projected_second = third_ez * second.y + other;
        auto const highest = projected_first > projected_second ? projected_first : projected_second;
        auto const lowest = projected_first > projected_second ? projected_second : projected_first;
        auto const extent = abs_third_ey * half_z;
        auto const radius = abs_third_ez * half_y + extent;
        if (lowest > radius) {
            return false;
        }
        auto const negative_radius = -abs_third_ez * half_y - extent;
        if (highest < negative_radius) {
            return false;
        }
    }
    auto const third_ex = first.x - third.x;
    auto const abs_third_ex = std::fabs(third_ex);
    {
        auto const negative_ez = -third_ez;
        auto const term = first.x * negative_ez;
        auto const projected_first = third_ex * first.z + term;
        auto const other = second.x * negative_ez;
        auto const projected_second = third_ex * second.z + other;
        auto const highest = projected_first > projected_second ? projected_first : projected_second;
        auto const lowest = projected_first > projected_second ? projected_second : projected_first;
        auto const extent = abs_third_ex * half_z;
        auto const radius = abs_third_ez * half_x + extent;
        if (lowest > radius) {
            return false;
        }
        auto const negative_radius = -abs_third_ez * half_x - extent;
        if (highest < negative_radius) {
            return false;
        }
    }
    auto const negative_ex = -third_ex;
    auto const term = second.y * negative_ex;
    auto const projected_second = third_ey * second.x + term;
    auto const other = third.y * negative_ex;
    auto const projected_third = third_ey * third.x + other;
    auto const highest = projected_second > projected_third ? projected_second : projected_third;
    auto const lowest = projected_second > projected_third ? projected_third : projected_second;
    auto const extent = abs_third_ex * half_y;
    auto const radius = abs_third_ey * half_x + extent;
    auto const negative_radius = -abs_third_ey * half_x - extent;
    return !(lowest > radius) && !(highest < negative_radius);
}

void OrientedBoundingBox::append_corners(std::vector<Vector3<float>>& points) const {
    GraphTools::CornerArray corners;
    compute_corners(corners);
    points.insert(points.end(), corners.begin(), corners.end());
}

void OrientedBoundingBox::draw_edges(DynamicDraw* draw) const {
    std::array<Vector3<float>, 8> corners;
    compute_corners(corners);
    for (auto const index : {0, 1, 2, 3, 4, 5, 6, 7, 0, 2, 1, 3, 4, 6, 5, 7, 0, 4, 1, 5, 2, 6, 3, 7}) {
        draw->vertex_at(&corners[index].x);
    }
}

namespace {
Vector3<float> remove_clamped_projection(Vector3<float> const& remaining, Vector3<float> const& axis, float projection, float half_extent) {
    if (projection <= -half_extent) {
        return remaining + axis * half_extent;
    }
    if (!(projection < half_extent)) {
        return remaining - axis * half_extent;
    }
    return remaining - axis * projection;
}
}

float OrientedBoundingBox::squared_distance_to(Vector3<float> const& point) const {
    auto offset = point - center;
    auto outside = remove_clamped_projection(offset, axes[0], dot(offset, axes[0]), half_extents.x);
    outside = remove_clamped_projection(outside, axes[1], dot(offset, axes[1]), half_extents.y);
    outside = remove_clamped_projection(outside, axes[2], dot(offset, axes[2]), half_extents.z);
    return outside.x * outside.x + outside.y * outside.y + outside.z * outside.z;
}

namespace {
using Matrix3 = std::array<std::array<float, 3>, 3>;
}

bool OrientedBoundingBox::intersects_oriented_box(OrientedBoundingBox const& second) const {
    Matrix3 rotation;
    Matrix3 absolute;
    for (std::size_t row = 0; row < 3; ++row) {
        for (std::size_t column = 0; column < 3; ++column) {
            rotation[row][column] = dot(axes[row], second.axes[column]);
            absolute[row][column] = std::fabs(rotation[row][column]);
        }
    }
    auto const offset = second.center - center;
    std::array const translation = {dot(axes[0], offset), dot(axes[1], offset), dot(axes[2], offset)};
    std::array const first_extents = {half_extents.x, half_extents.y, half_extents.z};
    std::array const second_extents = {second.half_extents.x, second.half_extents.y, second.half_extents.z};
    for (std::size_t axis = 0; axis < 3; ++axis) {
        auto const radius =
            second_extents[0] * absolute[axis][0] + second_extents[1] * absolute[axis][1] + second_extents[2] * absolute[axis][2];
        if (std::fabs(translation[axis]) > first_extents[axis] + radius) {
            return false;
        }
    }
    for (std::size_t axis = 0; axis < 3; ++axis) {
        auto const radius =
            first_extents[0] * absolute[0][axis] + first_extents[1] * absolute[1][axis] + first_extents[2] * absolute[2][axis];
        if (std::fabs(dot(offset, second.axes[axis])) > second_extents[axis] + radius) {
            return false;
        }
    }
    for (auto const& row : absolute) {
        for (auto const value : row) {
            if (value > (1.0f - small_magnitude_bound)) {
                return true;
            }
        }
    }
    auto const& a = first_extents;
    auto const& b = second_extents;
    auto const& r = rotation;
    auto const& t = translation;
    if (std::fabs(t[2] * r[1][0] - t[1] * r[2][0]) >
        a[1] * absolute[2][0] + a[2] * absolute[1][0] + (b[1] * absolute[0][2] + b[2] * absolute[0][1])) {
        return false;
    }
    if (std::fabs(t[2] * r[1][1] - t[1] * r[2][1]) >
        a[1] * absolute[2][1] + a[2] * absolute[1][1] + (b[0] * absolute[0][2] + b[2] * absolute[0][0])) {
        return false;
    }
    if (std::fabs(t[2] * r[1][2] - t[1] * r[2][2]) >
        a[1] * absolute[2][2] + a[2] * absolute[1][2] + (b[0] * absolute[0][1] + b[1] * absolute[0][0])) {
        return false;
    }
    if (std::fabs(t[0] * r[2][0] - t[2] * r[0][0]) >
        a[0] * absolute[2][0] + a[2] * absolute[0][0] + (b[1] * absolute[1][2] + b[2] * absolute[1][1])) {
        return false;
    }
    if (std::fabs(t[0] * r[2][1] - t[2] * r[0][1]) >
        a[0] * absolute[2][1] + a[2] * absolute[0][1] + (b[0] * absolute[1][2] + b[2] * absolute[1][0])) {
        return false;
    }
    if (std::fabs(t[0] * r[2][2] - t[2] * r[0][2]) >
        a[0] * absolute[2][2] + a[2] * absolute[0][2] + (b[0] * absolute[1][1] + b[1] * absolute[1][0])) {
        return false;
    }
    if (std::fabs(t[1] * r[0][0] - t[0] * r[1][0]) >
        a[0] * absolute[1][0] + a[1] * absolute[0][0] + (b[1] * absolute[2][2] + b[2] * absolute[2][1])) {
        return false;
    }
    if (std::fabs(t[1] * r[0][1] - t[0] * r[1][1]) >
        a[0] * absolute[1][1] + a[1] * absolute[0][1] + (b[0] * absolute[2][2] + b[2] * absolute[2][0])) {
        return false;
    }
    return !(std::fabs(t[1] * r[0][2] - t[0] * r[1][2]) >
             a[0] * absolute[1][2] + a[1] * absolute[0][2] + (b[0] * absolute[2][1] + b[1] * absolute[2][0]));
}

bool OrientedBoundingBox::intersects_axis_aligned_box(AxisAlignedBoundingBox const& other) const {
    OrientedBoundingBox const aligned{
        .center = other.center,
        .half_extents = other.half_extents,
        .axes = {Vector3<float>{.x = 1, .y = 0, .z = 0}, Vector3<float>{.x = 0, .y = 1, .z = 0}, Vector3<float>{.x = 0, .y = 0, .z = 1}},
    };
    return intersects_oriented_box(aligned);
}

bool OrientedBoundingBox::separated_along(float offset, float along, float half_extent) {
    return std::fabs(offset) > half_extent && offset * along >= 0;
}

bool OrientedBoundingBox::intersect_ray(Vector3<float> const& origin, Vector3<float> const& direction) const {
    auto const offset = origin - center;
    auto const along_first = dot(direction, axes[0]);
    if (separated_along(dot(offset, axes[0]), along_first, half_extents.x)) {
        return false;
    }
    auto const along_second = dot(direction, axes[1]);
    if (separated_along(dot(offset, axes[1]), along_second, half_extents.y)) {
        return false;
    }
    auto const along_third = dot(direction, axes[2]);
    if (separated_along(dot(offset, axes[2]), along_third, half_extents.z)) {
        return false;
    }
    auto const absolute_second = std::fabs(along_second);
    auto const absolute_third = std::fabs(along_third);
    Vector3<float> normal;
    cross_dispatched(direction, offset, normal);
    if (std::fabs(dot(normal, axes[0])) > half_extents.y * absolute_third + half_extents.z * absolute_second) {
        return false;
    }
    auto const absolute_first = std::fabs(along_first);
    if (std::fabs(dot(normal, axes[1])) > half_extents.x * absolute_third + half_extents.z * absolute_first) {
        return false;
    }
    return !(std::fabs(dot(normal, axes[2])) > half_extents.x * absolute_second + half_extents.y * absolute_first);
}

bool OrientedBoundingBox::intersect_segment(float length, Vector3<float> const& origin, Vector3<float> const& direction) const {
    if (length >= std::numeric_limits<float>::max()) {
        return intersect_ray(origin, direction);
    }
    auto const half_length = length * 0.5f;
    auto const scaled_x = direction.x * half_length;
    auto const scaled_y = direction.y * half_length;
    auto const shifted_x = scaled_x + origin.x;
    auto const shifted_y = scaled_y + origin.y;
    auto const offset_x = shifted_x - center.x;
    auto const offset_y = shifted_y - center.y;
    auto const scaled_z = half_length * direction.z;
    auto const shifted_z = scaled_z + origin.z;
    auto const offset_z = shifted_z - center.z;
    auto const& first_axis = axes[0];
    auto const& second_axis = axes[1];
    auto const& third_axis = axes[2];
    auto const along_first = std::fabs(first_axis.x * direction.x + first_axis.y * direction.y + direction.z * first_axis.z);
    auto const offset_first = std::fabs(first_axis.x * offset_x + first_axis.y * offset_y + offset_z * first_axis.z);
    if (offset_first > half_length * along_first + half_extents.x) {
        return false;
    }
    auto const along_second = std::fabs(direction.x * second_axis.x + direction.y * second_axis.y + direction.z * second_axis.z);
    auto const offset_second = std::fabs(offset_x * second_axis.x + offset_y * second_axis.y + offset_z * second_axis.z);
    if (offset_second > half_length * along_second + half_extents.y) {
        return false;
    }
    auto const along_third = std::fabs(direction.x * third_axis.x + direction.y * third_axis.y + direction.z * third_axis.z);
    auto const offset_third = std::fabs(offset_x * third_axis.x + offset_y * third_axis.y + offset_z * third_axis.z);
    if (offset_third > half_length * along_third + half_extents.z) {
        return false;
    }
    Vector3<float> const offset{.x = offset_x, .y = offset_y, .z = offset_z};
    Vector3<float> crossed;
    cross_dispatched(direction, offset, crossed);
    auto const crossed_first = std::fabs(crossed.x * first_axis.x + crossed.y * first_axis.y + crossed.z * first_axis.z);
    if (crossed_first > half_extents.y * along_third + along_second * half_extents.z) {
        return false;
    }
    auto const crossed_second = std::fabs(crossed.x * second_axis.x + crossed.y * second_axis.y + crossed.z * second_axis.z);
    if (crossed_second > half_extents.x * along_third + along_first * half_extents.z) {
        return false;
    }
    auto const crossed_third = std::fabs(crossed.x * third_axis.x + crossed.y * third_axis.y + crossed.z * third_axis.z);
    return !(crossed_third > half_extents.x * along_second + along_first * half_extents.y);
}

bool OrientedBoundingBox::overlaps(OrientedBoundingBox const* second_box) const {
    auto const& other = *second_box;
    auto const extents = component_array(half_extents);
    auto const other_extents = component_array(other.half_extents);
    auto const offset = other.center - center;
    std::array<std::array<float, 3>, 3> rotation;
    std::array<std::array<float, 3>, 3> absolute_rotation;
    std::array<float, 3> offset_along_axis;
    for (std::size_t axis = 0; axis != 3; ++axis) {
        for (std::size_t other_axis = 0; other_axis != 3; ++other_axis) {
            rotation[axis][other_axis] = dot(axes[axis], other.axes[other_axis]);
            absolute_rotation[axis][other_axis] = std::fabs(rotation[axis][other_axis]);
        }
        offset_along_axis[axis] = dot(axes[axis], offset);
    }
    for (std::size_t axis = 0; axis != 3; ++axis) {
        auto const& row = absolute_rotation[axis];
        auto const other_radius = other_extents[0] * row[0] + other_extents[1] * row[1] + other_extents[2] * row[2];
        if (std::fabs(offset_along_axis[axis]) > extents[axis] + other_radius) {
            return false;
        }
    }
    for (std::size_t other_axis = 0; other_axis != 3; ++other_axis) {
        auto const radius = extents[0] * absolute_rotation[0][other_axis] + extents[1] * absolute_rotation[1][other_axis] +
                            extents[2] * absolute_rotation[2][other_axis];
        if (std::fabs(dot(other.axes[other_axis], offset)) > other_extents[other_axis] + radius) {
            return false;
        }
    }
    auto const nearly_parallel = std::ranges::any_of(absolute_rotation, [](std::array<float, 3> const& row) {
        return std::ranges::any_of(row, [](float value) { return value > 0.99999976f; });
    });
    if (nearly_parallel) {
        return true;
    }
    for (std::size_t axis = 0; axis != 3; ++axis) {
        auto const next = (axis + 1) % 3;
        auto const after_next = (axis + 2) % 3;
        auto const lower = std::min(next, after_next);
        auto const upper = std::max(next, after_next);
        for (std::size_t other_axis = 0; other_axis != 3; ++other_axis) {
            std::size_t const other_lower = other_axis == 0 ? 1 : 0;
            std::size_t const other_upper = other_axis == 2 ? 1 : 2;
            auto const distance =
                offset_along_axis[after_next] * rotation[next][other_axis] - offset_along_axis[next] * rotation[after_next][other_axis];
            auto const radius = extents[lower] * absolute_rotation[upper][other_axis] + extents[upper] * absolute_rotation[lower][other_axis];
            auto const other_radius = other_extents[other_lower] * absolute_rotation[axis][other_upper] +
                                      other_extents[other_upper] * absolute_rotation[axis][other_lower];
            if (std::fabs(distance) > radius + other_radius) {
                return false;
            }
        }
    }
    return true;
}

bool OrientedBoundingBox::contains_point(Vector3<float> const* point) const {
    auto const offset = *point - center;
    return std::fabs(dot(offset, axes[0])) <= half_extents.x && std::fabs(dot(offset, axes[1])) <= half_extents.y &&
           std::fabs(dot(offset, axes[2])) <= half_extents.z;
}

bool OrientedBoundingBox::contains(Frustum const* frustum, bool* inside) const {
    std::size_t planes_beyond = 0;
    for (auto const& plane : frustum->planes) {
        auto const radius = half_extents.x * std::fabs(dot(plane.normal, axes[0])) + half_extents.y * std::fabs(dot(plane.normal, axes[1])) +
                            half_extents.z * std::fabs(dot(plane.normal, axes[2]));
        auto const distance = plane.offset + dot(plane.normal, center);
        if (distance < -radius) {
            return false;
        }
        if (distance > radius) {
            ++planes_beyond;
        }
    }
    *inside = planes_beyond == frustum->planes.size();
    return true;
}

bool OrientedBoundingBox::intersects_sphere(Vector4<float> const* sphere) const {
    auto const* const half = &half_extents;
    Vector3<float> const offset{.x = sphere->x - center.x, .y = sphere->y - center.y, .z = sphere->z - center.z};
    auto const excess_first = std::fabs(dot(offset, axes[0])) - half->x;
    auto const excess_second = std::fabs(dot(offset, axes[1])) - half->y;
    auto const excess_third = std::fabs(dot(offset, axes[2])) - half->z;
    auto const radius = sphere->w;
    if (!(excess_first <= 0.0f)) {
        if (!(excess_second <= 0.0f)) {
            auto const squared_second = excess_second * excess_second;
            auto const squared_radius = radius * radius;
            auto const partial = excess_first * excess_first + squared_second;
            if (!(excess_third <= 0.0f)) {
                return excess_third * excess_third + partial <= squared_radius;
            }
            return partial <= squared_radius;
        }
        if (!(excess_third <= 0.0f)) {
            auto const squared_radius = radius * radius;
            auto const squared_third = excess_third * excess_third;
            return excess_first * excess_first + squared_third <= squared_radius;
        }
        return excess_first <= radius;
    }
    if (!(excess_second <= 0.0f)) {
        if (!(excess_third <= 0.0f)) {
            auto const squared_radius = radius * radius;
            auto const squared_third = excess_third * excess_third;
            return excess_second * excess_second + squared_third <= squared_radius;
        }
        return excess_second <= radius;
    }
    if (!(excess_third <= 0.0f)) {
        return excess_third <= radius;
    }
    return true;
}
}
