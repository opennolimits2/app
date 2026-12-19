#include "engine/axis_aligned_bounding_box.hpp"

#include "engine/bounding_volume.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/frustum.hpp"
#include "engine/game_object.hpp"
#include "engine/get_vertex_pos_at.hpp"
#include "engine/graph_tools.hpp"
#include "engine/intersection.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/obb_intersection_object.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/ray_intersection.hpp"
#include "engine/shadow_manager.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace engine {
void AxisAlignedBoundingBox::set_from_points(std::uint64_t count, GraphTools::GetVertexPosAt* points) {
    if (count == 0) {
        *this = {};
        return;
    }
    auto const first = points->vertex_position_at(0);
    Vector3<float> minimum = first;
    Vector3<float> maximum = first;
    for (std::uint64_t index = 1; index != count; ++index) {
        auto const point = points->vertex_position_at(index);
        extend_extent(point.x, minimum.x, maximum.x);
        extend_extent(point.y, minimum.y, maximum.y);
        extend_extent(point.z, minimum.z, maximum.z);
    }
    set_from_minimum_and_maximum(minimum, maximum);
}

void AxisAlignedBoundingBox::set_from_minimum_and_maximum(Vector3<float> const& minimum, Vector3<float> const& maximum) {
    half_extents = (maximum - minimum) * 0.5f;
    center = minimum + half_extents;
}

void AxisAlignedBoundingBox::set_from_oriented_box(OrientedBoundingBox const& box) {
    std::array const extents = {
        box.axes[0] * box.half_extents.x,
        box.axes[1] * box.half_extents.y,
        box.axes[2] * box.half_extents.z,
    };
    half_extents = componentwise_absolute(extents[0]) + componentwise_absolute(extents[1]) + componentwise_absolute(extents[2]);
    center = box.center;
}

void AxisAlignedBoundingBox::merge(AxisAlignedBoundingBox const& other) {
    auto const lower_x = other.center.x - other.half_extents.x;
    auto const upper_x = other.center.x + other.half_extents.x;
    auto const own_lower_x = center.x - half_extents.x;
    auto const own_upper_x = center.x + half_extents.x;
    auto const minimum_x = lower_x < own_lower_x ? lower_x : own_lower_x;
    auto const maximum_x = upper_x > own_upper_x ? upper_x : own_upper_x;
    auto const half_x = (maximum_x - minimum_x) * 0.5f;
    auto const lower_y = other.center.y - other.half_extents.y;
    auto const upper_y = other.center.y + other.half_extents.y;
    auto const own_lower_y = center.y - half_extents.y;
    auto const own_upper_y = center.y + half_extents.y;
    auto const minimum_y = lower_y < own_lower_y ? lower_y : own_lower_y;
    auto const maximum_y = upper_y > own_upper_y ? upper_y : own_upper_y;
    auto const half_y = (maximum_y - minimum_y) * 0.5f;
    auto const lower_z = other.center.z - other.half_extents.z;
    auto const upper_z = other.center.z + other.half_extents.z;
    auto const own_lower_z = center.z - half_extents.z;
    auto const own_upper_z = center.z + half_extents.z;
    auto const minimum_z = lower_z < own_lower_z ? lower_z : own_lower_z;
    auto const maximum_z = upper_z > own_upper_z ? upper_z : own_upper_z;
    auto const half_z = (maximum_z - minimum_z) * 0.5f;
    half_extents.x = half_x;
    center.x = minimum_x + half_x;
    half_extents.y = half_y;
    center.y = minimum_y + half_y;
    half_extents.z = half_z;
    center.z = minimum_z + half_z;
}

bool AxisAlignedBoundingBox::is_point_inside(Vector3<float> const& point) const {
    if (std::fabs(point.x - center.x) >= half_extents.x) {
        return false;
    }
    if (std::fabs(point.y - center.y) >= half_extents.y) {
        return false;
    }
    return !(std::fabs(point.z - center.z) >= half_extents.z);
}

float AxisAlignedBoundingBox::squared_distance_to(Vector3<float> const& point) const {
    constexpr auto ZERO = 0.0f;
    auto const delta_x = point.x - center.x;
    auto const half_x = half_extents.x;
    auto const above_x = delta_x - half_x;
    auto const above_x_squared = above_x * above_x;
    auto const high_x = above_x_squared + ZERO;
    auto const outside_x = delta_x <= half_x ? ZERO : high_x;
    auto const below_x = delta_x + half_x;
    auto const below_x_squared = below_x * below_x;
    auto const low_x = below_x_squared + ZERO;
    auto const squared_x = !(delta_x < -half_x) ? outside_x : low_x;
    auto const delta_y = point.y - center.y;
    auto const half_y = half_extents.y;
    auto const above_y = delta_y - half_y;
    auto const above_y_squared = above_y * above_y;
    auto const high_y = squared_x + above_y_squared;
    auto const outside_y = delta_y <= half_y ? squared_x : high_y;
    auto const below_y = delta_y + half_y;
    auto const below_y_squared = below_y * below_y;
    auto const low_y = squared_x + below_y_squared;
    auto const squared_xy = delta_y < -half_y ? low_y : outside_y;
    auto const delta_z = point.z - center.z;
    auto const half_z = half_extents.z;
    auto term_z = delta_z + half_z;
    if (!(delta_z < -half_z)) {
        if (delta_z <= half_z) {
            return squared_xy;
        }
        term_z = delta_z - half_z;
    }
    auto const term_z_squared = term_z * term_z;
    return squared_xy + term_z_squared;
}

bool AxisAlignedBoundingBox::is_inside(AxisAlignedBoundingBox const& outer) const {
    auto const extent_x = outer.half_extents.x - half_extents.x;
    if (extent_x < 0) {
        return false;
    }
    if (std::fabs(center.x - outer.center.x) > extent_x) {
        return false;
    }
    auto const extent_y = outer.half_extents.y - half_extents.y;
    if (extent_y < 0) {
        return false;
    }
    if (std::fabs(center.y - outer.center.y) > extent_y) {
        return false;
    }
    auto const extent_z = outer.half_extents.z - half_extents.z;
    if (extent_z < 0) {
        return false;
    }
    return !(std::fabs(center.z - outer.center.z) > extent_z);
}

AxisAlignedBoundingBox AxisAlignedBoundingBox::transformed(Matrix4x3rm<float> const& matrix) const {
    auto const minimum = center - half_extents;
    auto const maximum = center + half_extents;
    std::array const corners = {
        Vector3<float>{.x = minimum.x, .y = minimum.y, .z = minimum.z}, Vector3<float>{.x = maximum.x, .y = minimum.y, .z = minimum.z},
        Vector3<float>{.x = minimum.x, .y = maximum.y, .z = minimum.z}, Vector3<float>{.x = maximum.x, .y = maximum.y, .z = minimum.z},
        Vector3<float>{.x = minimum.x, .y = minimum.y, .z = maximum.z}, Vector3<float>{.x = maximum.x, .y = minimum.y, .z = maximum.z},
        Vector3<float>{.x = minimum.x, .y = maximum.y, .z = maximum.z}, Vector3<float>{.x = maximum.x, .y = maximum.y, .z = maximum.z},
    };
    Vector3<float> lower;
    transform_point_matrix4x3rm_dispatched(matrix, corners[0], lower);
    auto upper = lower;
    for (std::size_t index = 1; index < corners.size(); ++index) {
        Vector3<float> point;
        transform_point_matrix4x3rm_dispatched(matrix, corners[index], point);
        for (auto component : {&Vector3<float>::x, &Vector3<float>::y, &Vector3<float>::z}) {
            if (point.*component > upper.*component) {
                upper.*component = point.*component;
            } else if (point.*component < lower.*component) {
                lower.*component = point.*component;
            }
        }
    }
    AxisAlignedBoundingBox result;
    result.set_from_minimum_and_maximum(lower, upper);
    return result;
}

std::int32_t AxisAlignedBoundingBox::side_of_plane(Plane<float> const& plane) const {
    auto const& normal = plane.normal;
    auto const partial = half_extents.x * std::fabs(normal.x) + half_extents.y * std::fabs(normal.y);
    auto const radius = half_extents.z * std::fabs(normal.z) + partial;
    auto const negative_radius = -half_extents.z * std::fabs(normal.z) - partial;
    auto const distance = plane.offset + (normal.x * center.x + normal.y * center.y + normal.z * center.z);
    if (distance < negative_radius) {
        return -1;
    }
    return distance > radius ? 1 : 0;
}

bool AxisAlignedBoundingBox::sweep_hits_axis_aligned(Vector3<float> const* direction, AxisAlignedBoundingBox const* target, float maximum_distance) const {
    OrientedBoundingBox const identity_box = {
        .center = center,
        .half_extents = half_extents,
        .axes = {{{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}}},
    };
    return identity_box.sweep_hits_axis_aligned(direction, target, maximum_distance);
}

bool AxisAlignedBoundingBox::sweep_hits_oriented(Vector3<float> const* direction, OrientedBoundingBox const* other, float maximum_distance) const {
    Vector3<float> const reversed = {.x = -direction->x, .y = -direction->y, .z = -direction->z};
    return other->sweep_hits_axis_aligned(&reversed, this, maximum_distance);
}

void AxisAlignedBoundingBox::draw_edges(DynamicDraw* draw) const {
    auto const maximum_x = center.x + half_extents.x;
    auto const maximum_y = center.y + half_extents.y;
    auto const maximum_z = center.z + half_extents.z;
    auto const minimum_x = center.x - half_extents.x;
    auto const minimum_y = center.y - half_extents.y;
    auto const minimum_z = center.z - half_extents.z;
    draw->vertex(maximum_x, maximum_y, maximum_z);
    draw->vertex(maximum_x, maximum_y, minimum_z);
    draw->vertex(maximum_x, minimum_y, maximum_z);
    draw->vertex(maximum_x, minimum_y, minimum_z);
    draw->vertex(minimum_x, maximum_y, maximum_z);
    draw->vertex(minimum_x, maximum_y, minimum_z);
    draw->vertex(minimum_x, minimum_y, maximum_z);
    draw->vertex(minimum_x, minimum_y, minimum_z);
    draw->vertex(maximum_x, maximum_y, maximum_z);
    draw->vertex(maximum_x, minimum_y, maximum_z);
    draw->vertex(maximum_x, maximum_y, minimum_z);
    draw->vertex(maximum_x, minimum_y, minimum_z);
    draw->vertex(minimum_x, maximum_y, maximum_z);
    draw->vertex(minimum_x, minimum_y, maximum_z);
    draw->vertex(minimum_x, maximum_y, minimum_z);
    draw->vertex(minimum_x, minimum_y, minimum_z);
    draw->vertex(maximum_x, maximum_y, maximum_z);
    draw->vertex(minimum_x, maximum_y, maximum_z);
    draw->vertex(maximum_x, minimum_y, maximum_z);
    draw->vertex(minimum_x, minimum_y, maximum_z);
    draw->vertex(maximum_x, minimum_y, minimum_z);
    draw->vertex(minimum_x, minimum_y, minimum_z);
    draw->vertex(maximum_x, maximum_y, minimum_z);
    draw->vertex(minimum_x, maximum_y, minimum_z);
}

bool AxisAlignedBoundingBox::overlaps(AxisAlignedBoundingBox const& other) const {
    if (std::fabs(center.x - other.center.x) >= half_extents.x + other.half_extents.x) {
        return false;
    }
    if (std::fabs(center.y - other.center.y) >= half_extents.y + other.half_extents.y) {
        return false;
    }
    return !(std::fabs(center.z - other.center.z) >= half_extents.z + other.half_extents.z);
}

bool AxisAlignedBoundingBox::ray_hits(Vector3<float> const* origin, Vector3<float> const* direction) const {
    Vector3<float> delta;
    delta.x = origin->x - center.x;
    if (std::fabs(origin->x - center.x) > half_extents.x && delta.x * direction->x >= 0) {
        return false;
    }
    delta.y = origin->y - center.y;
    if (std::fabs(origin->y - center.y) > half_extents.y && delta.y * direction->y >= 0) {
        return false;
    }
    delta.z = origin->z - center.z;
    if (std::fabs(origin->z - center.z) > half_extents.z && delta.z * direction->z >= 0) {
        return false;
    }
    Vector3<float> crossed;
    cross_dispatched(*direction, delta, crossed);
    auto const absolute_x = std::fabs(direction->x);
    auto const absolute_y = std::fabs(direction->y);
    auto const absolute_z = std::fabs(direction->z);
    if (std::fabs(crossed.x) > half_extents.y * absolute_z + absolute_y * half_extents.z) {
        return false;
    }
    if (std::fabs(crossed.y) > half_extents.x * absolute_z + half_extents.z * absolute_x) {
        return false;
    }
    return !(std::fabs(crossed.z) > half_extents.x * absolute_y + half_extents.y * absolute_x);
}

struct PlaneExtent {
    float distance;
    float lower;
    float upper;
};

PlaneExtent AxisAlignedBoundingBox::aligned_box_plane_extent(Plane<float> const& plane) const {
    auto const absolute_x = std::fabs(plane.normal.x);
    auto const absolute_y = std::fabs(plane.normal.y);
    auto const absolute_z = std::fabs(plane.normal.z);
    auto const extent = half_extents.x * absolute_x + half_extents.y * absolute_y;
    return {.distance = plane.offset + dot(plane.normal, center),
            .lower = -(half_extents.z * absolute_z) - extent,
            .upper = half_extents.z * absolute_z + extent};
}

bool AxisAlignedBoundingBox::intersects_sphere(Vector4<float> const* sphere) const {
    auto const& center = this->center;
    auto const& half = half_extents;
    float squared = 0.0f;
    if (sphere->z < center.z - half.z) {
        auto const distance = sphere->z - (center.z - half.z);
        squared = distance * distance;
    } else if (sphere->z > center.z + half.z) {
        auto const distance = sphere->z - (center.z + half.z);
        squared = distance * distance;
    }
    if (sphere->y < center.y - half.y) {
        auto const distance = sphere->y - (center.y - half.y);
        squared = distance * distance + squared;
    } else if (sphere->y > center.y + half.y) {
        auto const distance = sphere->y - (center.y + half.y);
        squared = distance * distance + squared;
    }
    if (sphere->x < center.x - half.x) {
        auto const distance = sphere->x - (center.x - half.x);
        squared = distance * distance + squared;
    } else if (sphere->x > center.x + half.x) {
        auto const distance = sphere->x - (center.x + half.x);
        squared = distance * distance + squared;
    }
    return squared <= sphere->w * sphere->w;
}

bool AxisAlignedBoundingBox::inside_frustum(Frustum const* frustum, bool* inside) const {
    std::array<PlaneExtent, 6> extents;
    for (std::size_t index = frustum->planes.size(); index-- != 0;) {
        extents[index] = aligned_box_plane_extent(frustum->planes[index]);
        if (extents[index].distance < extents[index].lower) {
            return false;
        }
    }
    std::uint32_t beyond_count = 0;
    for (std::size_t index = extents.size(); index-- != 0;) {
        beyond_count += static_cast<std::uint32_t>(extents[index].distance > extents[index].upper);
    }
    *inside = beyond_count == 6;
    return true;
}

bool AxisAlignedBoundingBox::ray_hits_within(float maximum_distance, Vector3<float> const* origin, Vector3<float> const* direction) const {
    if (maximum_distance >= std::numeric_limits<float>::max()) {
        return ray_hits(origin, direction);
    }
    constexpr float ZERO = 0;
    auto const half_distance = maximum_distance * 0.5f;
    auto const scaled_z = half_distance * direction->z;
    auto const shifted_z = scaled_z + origin->z;
    auto const offset_z = shifted_z - center.z;
    auto const scaled_x = direction->x * half_distance;
    auto const scaled_y = direction->y * half_distance;
    auto const shifted_x = scaled_x + origin->x;
    auto const shifted_y = scaled_y + origin->y;
    auto const offset_x = shifted_x - center.x;
    auto const offset_y = shifted_y - center.y;
    Vector3<float> const offset{.x = offset_x, .y = offset_y, .z = offset_z};
    auto const direction_y_zero = ZERO * direction->y;
    auto const direction_x_first = direction->x + direction_y_zero + direction->z * ZERO;
    auto const direction_first = std::fabs(direction_x_first);
    auto const offset_y_zero = ZERO * offset_y;
    auto const offset_first = std::fabs(offset_x + offset_y_zero + offset_z * ZERO);
    auto const limit_first = half_distance * direction_first + half_extents.x;
    if (offset_first > limit_first) {
        return false;
    }
    auto const direction_second = std::fabs(direction->x * ZERO + direction->y + direction->z * ZERO);
    auto const offset_second = std::fabs(offset_x * ZERO + offset_y + offset_z * ZERO);
    auto const limit_second = half_distance * direction_second + half_extents.y;
    if (offset_second > limit_second) {
        return false;
    }
    auto const direction_third = std::fabs(direction->z + (direction->x * ZERO + direction_y_zero));
    auto const offset_third = std::fabs(offset_z + (offset_x * ZERO + offset_y_zero));
    auto const limit_third = half_distance * direction_third + half_extents.z;
    if (offset_third > limit_third) {
        return false;
    }
    Vector3<float> crossed;
    cross_dispatched(*direction, offset, crossed);
    auto const crossed_y_zero = crossed.y * ZERO;
    auto const crossed_first = std::fabs(crossed.x + crossed_y_zero + crossed.z * ZERO);
    auto const crossed_limit_first = half_extents.y * direction_third + direction_second * half_extents.z;
    if (crossed_first > crossed_limit_first) {
        return false;
    }
    auto const crossed_second = std::fabs(crossed.x * ZERO + crossed.y + crossed.z * ZERO);
    auto const crossed_limit_second = half_extents.x * direction_third + direction_first * half_extents.z;
    if (crossed_second > crossed_limit_second) {
        return false;
    }
    auto const crossed_third = std::fabs(crossed.z + (crossed.x * ZERO + crossed_y_zero));
    auto const crossed_limit_third = half_extents.x * direction_second + direction_first * half_extents.y;
    return !(crossed_third > crossed_limit_third);
}
}
