#include "engine/intersection.hpp"

#include "engine/allege.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/linear_algebra.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace engine {
namespace {
constexpr std::uint32_t MAXIMUM_CLIP_PLANE_COUNT = 32;
}

namespace {
double add_corner_angle(double angle, double cosine) {
    constexpr double PI = std::numbers::pi;
    if (cosine <= -1) {
        return angle + PI;
    }
    if (cosine < 1) {
        return angle + std::acos(cosine);
    }
    return angle;
}
}

bool triangle_contains_point(Vector3<float> const& first, Vector3<float> const& second, Vector3<float> const& third, Vector3<float> const& point) {
    constexpr double SMALLEST_SQUARE = 0x1p-126;
    auto const first_edge = second - third;
    auto const second_edge = second - first;
    Vector3<float> normal;
    cross_dispatched(first_edge, second_edge, normal);
    auto const absolute_x = std::fabs(normal.x);
    auto const absolute_y = std::fabs(normal.y);
    auto const absolute_z = std::fabs(normal.z);
    auto horizontal = &Vector3<float>::y;
    auto vertical = &Vector3<float>::z;
    if (absolute_y >= absolute_x && absolute_y >= absolute_z) {
        horizontal = &Vector3<float>::x;
    } else if (absolute_z >= absolute_x && absolute_z >= absolute_y) {
        horizontal = &Vector3<float>::x;
        vertical = &Vector3<float>::y;
    }
    auto const relative = [&](Vector3<float> const& corner) {
        return Vector2<double>{.x = corner.*horizontal - point.*horizontal, .y = corner.*vertical - point.*vertical};
    };
    auto const a = relative(first);
    auto const a_square = a.x * a.x + a.y * a.y;
    if (a_square < SMALLEST_SQUARE) {
        return true;
    }
    auto const b = relative(second);
    auto const b_square = b.x * b.x + b.y * b.y;
    if (b_square < SMALLEST_SQUARE) {
        return true;
    }
    auto const c = relative(third);
    auto const c_square = c.x * c.x + c.y * c.y;
    if (c_square < SMALLEST_SQUARE) {
        return true;
    }
    auto const a_length = std::sqrt(a_square);
    auto const b_length = std::sqrt(b_square);
    auto const c_length = std::sqrt(c_square);
    Vector2<double> const a_unit{.x = a.x / a_length, .y = a.y / a_length};
    Vector2<double> const b_unit{.x = b.x / b_length, .y = b.y / b_length};
    Vector2<double> const c_unit{.x = c.x / c_length, .y = c.y / c_length};
    auto const ab = a_unit.x * b_unit.x + a_unit.y * b_unit.y;
    double angle = 0;
    if (ab >= 1) {
        angle = 0;
    } else if (ab <= -1) {
        angle = std::numbers::pi;
    } else {
        angle = std::acos(ab);
    }
    angle = add_corner_angle(angle, b_unit.x * c_unit.x + b_unit.y * c_unit.y);
    angle = add_corner_angle(angle, c_unit.x * a_unit.x + c_unit.y * a_unit.y);
    return angle > 0x1.8eec82110f9e5p2;
}

bool intersect_ray_with_plane(Vector3<float> const& origin, Vector3<float> const& direction, Plane<float> const& plane,
                              Vector3<float>& intersection, float* distance) {
    auto denominator = dot(plane.normal, direction);
    auto magnitude = std::fabs(denominator);
    if (magnitude > small_magnitude_bound) {
        auto along = -(dot(plane.normal, origin) + plane.offset) / denominator;
        if (distance != nullptr) {
            *distance = along;
        }
        intersection = direction * along + origin;
    }
    return magnitude > small_magnitude_bound;
}

float squared_distance_between_line_and_clamped_line(Vector3<float> const* first_origin, Vector3<float> const* first_direction,
                                                     Vector3<float> const* second_origin, Vector3<float> const* second_direction, float limit,
                                                     float* first_parameter, float* second_parameter) {
    auto const offset_x = first_origin->x - second_origin->x;
    auto const offset_y = first_origin->y - second_origin->y;
    auto const offset_z = first_origin->z - second_origin->z;
    auto const planar_direction_dot = first_direction->x * second_direction->x + first_direction->y * second_direction->y;
    auto const direction_dot = first_direction->z * second_direction->z + planar_direction_dot;
    auto const planar_first_projection = offset_x * first_direction->x + offset_y * first_direction->y;
    auto const first_projection = offset_z * first_direction->z + planar_first_projection;
    auto const planar_squared_offset = offset_x * offset_x + offset_y * offset_y;
    auto squared_offset = offset_z * offset_z + planar_squared_offset;
    auto const determinant = std::fabs(-direction_dot * direction_dot + 1.0f);
    auto const store_first = [first_parameter](float value) {
        if (first_parameter != nullptr) {
            *first_parameter = value;
        }
    };
    auto const store_second = [second_parameter](float value) {
        if (second_parameter != nullptr) {
            *second_parameter = value;
        }
    };
    if (!(determinant >= small_magnitude_bound)) {
        squared_offset = -first_projection * first_projection + squared_offset;
        store_first(-first_projection);
        store_second(0.0f);
        return std::fabs(squared_offset);
    }
    auto const negative_direction_dot = -first_direction->z * second_direction->z - planar_direction_dot;
    auto const planar_second_projection = offset_x * second_direction->x + offset_y * second_direction->y;
    auto const second_projection = offset_z * second_direction->z + planar_second_projection;
    auto const negative_second_projection = -offset_z * second_direction->z - planar_second_projection;
    auto const distance_term = negative_direction_dot * first_projection + second_projection;
    auto const negative_scaled_determinant = -(determinant * limit);
    if (!(distance_term >= negative_scaled_determinant)) {
        auto const clamped_first = direction_dot * limit + first_projection;
        auto const closest_first_parameter = -direction_dot * limit - first_projection;
        auto const folded = negative_second_projection * 2.0f - limit;
        auto const negative_limit = -limit;
        auto const scaled = folded * negative_limit;
        squared_offset += -clamped_first * clamped_first + scaled;
        store_first(closest_first_parameter);
        store_second(negative_limit);
        return std::fabs(squared_offset);
    }
    auto const scaled_determinant = determinant * limit;
    if (!(distance_term <= scaled_determinant)) {
        auto const clamped_first = negative_direction_dot * limit + first_projection;
        auto const closest_first_parameter = -negative_direction_dot * limit - first_projection;
        auto const folded = negative_second_projection * 2.0f + limit;
        auto const scaled = folded * limit;
        squared_offset += -clamped_first * clamped_first + scaled;
        store_first(closest_first_parameter);
        store_second(limit);
        return std::fabs(squared_offset);
    }
    auto const inverse_determinant = 1.0f / determinant;
    auto const closest_first_parameter = (direction_dot * second_projection - first_projection) * inverse_determinant;
    auto const closest_second_parameter = distance_term * inverse_determinant;
    auto const first_mix = negative_direction_dot * closest_second_parameter + closest_first_parameter;
    auto const first_total = first_projection * 2.0f + first_mix;
    auto const second_mix = negative_direction_dot * closest_first_parameter + closest_second_parameter;
    auto const second_total = negative_second_projection * 2.0f + second_mix;
    auto const second_scaled = closest_second_parameter * second_total;
    squared_offset += closest_first_parameter * first_total + second_scaled;
    store_first(closest_first_parameter);
    store_second(closest_second_parameter);
    return std::fabs(squared_offset);
}

float squared_distance_to_segment(Vector3<float> const& point, Vector3<float> const& start, Vector3<float> const& direction, float& parameter) {
    auto const offset = point - start;
    auto const projection = direction.z * offset.z + (direction.x * offset.x + direction.y * offset.y);
    parameter = projection;
    if (projection <= 0) {
        parameter = 0;
        return squared_length(offset);
    }
    auto const direction_length = squared_length(direction);
    if (!(projection < direction_length)) {
        parameter = 1;
        return squared_length(offset - direction);
    }
    auto const ratio = projection / direction_length;
    parameter = ratio;
    return squared_length(offset - direction * ratio);
}

double squared_distance_to_segment(Vector3<double> const& point, Vector3<double> const& start, Vector3<double> const& direction, double& parameter) {
    auto const offset = point - start;
    auto const projection = direction.z * offset.z + (direction.x * offset.x + direction.y * offset.y);
    parameter = projection;
    if (projection <= 0) {
        parameter = 0;
        return squared_length(offset);
    }
    auto const direction_length = squared_length(direction);
    if (!(projection < direction_length)) {
        parameter = 1;
        return squared_length(offset - direction);
    }
    auto const ratio = projection / direction_length;
    parameter = ratio;
    return squared_length(offset - direction * ratio);
}

bool clip_segment_to_planes(Vector3<float> const* from, Vector3<float> const* to, Plane<float> const* planes, std::uint32_t plane_count,
                            Vector3<float>* clipped_from, Vector3<float>* clipped_to) {
    ASSERT(plane_count <= MAXIMUM_CLIP_PLANE_COUNT);
    *clipped_from = *from;
    *clipped_to = *to;
    if (plane_count == 0) {
        return true;
    }
    std::uint32_t outside_from = 0;
    std::uint32_t outside_to = 0;
    std::uint32_t plane_bit = 1;
    for (std::uint32_t index = 0; index != plane_count; ++index, plane_bit <<= 1) {
        auto const& plane = planes[index];
        auto const from_distance = plane_distance(plane, *from);
        outside_from = (from_distance < 0.0f ? plane_bit : 0U) | outside_from;
        auto const to_distance = plane.offset + (plane.normal.x * to->x + plane.normal.y * to->y + plane.normal.z * to->z);
        outside_to = (to_distance < 0.0f ? plane_bit : 0U) | outside_to;
        if ((outside_to & outside_from) != 0) {
            return false;
        }
    }
    auto const clipped_planes = outside_from | outside_to;
    if (clipped_planes == 0) {
        return true;
    }
    plane_bit = 1;
    for (std::uint32_t index = 0; index != plane_count; ++index, plane_bit <<= 1) {
        if ((plane_bit & clipped_planes) == 0) {
            continue;
        }
        auto const& plane = planes[index];
        auto const from_distance = plane_distance(plane, *clipped_from);
        auto const to_distance = plane.offset + (plane.normal.x * clipped_to->x + plane.normal.y * clipped_to->y + plane.normal.z * clipped_to->z);
        if (from_distance < 0.0f && to_distance < 0.0f) {
            return false;
        }
        if (from_distance < 0.0f) {
            auto const denominator = to_distance - from_distance;
            auto const quotient = to_distance / denominator;
            auto const ratio = denominator != 0.0f ? quotient : 0.0f;
            auto const x = ratio * (clipped_from->x - clipped_to->x) + clipped_to->x;
            auto const y = ratio * (clipped_from->y - clipped_to->y) + clipped_to->y;
            auto const z = ratio * (clipped_from->z - clipped_to->z) + clipped_to->z;
            *clipped_from = {.x = x, .y = y, .z = z};
            continue;
        }
        if (!(to_distance < 0.0f)) {
            continue;
        }
        auto const denominator = from_distance - to_distance;
        auto const quotient = from_distance / denominator;
        auto const ratio = denominator != 0.0f ? quotient : 0.0f;
        auto const x = ratio * (clipped_to->x - clipped_from->x) + clipped_from->x;
        auto const y = ratio * (clipped_to->y - clipped_from->y) + clipped_from->y;
        auto const z = ratio * (clipped_to->z - clipped_from->z) + clipped_from->z;
        *clipped_to = {.x = x, .y = y, .z = z};
    }
    return true;
}

namespace {
constexpr auto PERPENDICULAR_AXIS_LIMIT = 1.0e-6f;

struct PerpendicularBasis {
    Vector3<float> first;
    Vector3<float> second;
};

PerpendicularBasis perpendicular_basis(Vector3<float> const& axis) {
    auto const axis_z_squared = axis.z * axis.z;
    if (!(std::fabs(axis.x) >= std::fabs(axis.y))) {
        auto const length_squared = axis.y * axis.y + axis_z_squared;
        auto inverse_length = 0.0f;
        if (length_squared != 0.0f) {
            inverse_length = 1.0f / std::sqrt(length_squared);
        }
        auto const first_y = axis.z * inverse_length;
        auto const first_z = inverse_length * -axis.y;
        auto const second_x_term = first_y * -axis.z;
        auto const second_x = axis.y * first_z + second_x_term;
        auto const second_y = first_z * -axis.x;
        auto const second_z = first_y * axis.x;
        return {.first = {.x = 0.0f, .y = first_y, .z = first_z}, .second = {.x = second_x, .y = second_y, .z = second_z}};
    }
    auto const length_squared = axis.x * axis.x + axis_z_squared;
    auto inverse_length = 0.0f;
    if (length_squared != 0.0f) {
        inverse_length = 1.0f / std::sqrt(length_squared);
    }
    auto const first_x = inverse_length * -axis.z;
    auto const first_z = axis.x * inverse_length;
    auto const second_x = axis.y * first_z;
    auto const second_y_term = first_z * -axis.x;
    auto const second_y = axis.z * first_x + second_y_term;
    auto const second_z = -axis.y * first_x;
    return {.first = {.x = first_x, .y = 0.0f, .z = first_z}, .second = {.x = second_x, .y = second_y, .z = second_z}};
}

std::int32_t sorted_parameter_pair(float* parameters) {
    if (parameters[0] > parameters[1]) {
        auto const first = parameters[0];
        auto const second = parameters[1];
        parameters[0] = second;
        parameters[1] = first;
    }
    return 2;
}
}

std::int32_t Cylinder::intersect_ray(Vector3<float> const* origin, Vector3<float> const* direction, float* parameters) const {
    auto const basis = perpendicular_basis(axis);
    auto const half_length = length * 0.5f;
    auto const radius_squared = radius * radius;
    Vector3<float> const offset = {.x = origin->x - base.x, .y = origin->y - base.y, .z = origin->z - base.z};
    auto const first_offset = dot(basis.first, offset);
    auto const second_offset = dot(basis.second, offset);
    auto const axial_offset = dot(axis, offset);
    auto const axial_direction = dot(axis, *direction);
    auto const absolute_axial_direction = std::fabs(axial_direction);
    if (absolute_axial_direction >= 0.999999f) {
        auto const remaining = radius_squared - first_offset * first_offset - second_offset * second_offset;
        if (remaining < 0.0f) {
            return 0;
        }
        if (!(axial_direction > 0.0f)) {
            parameters[0] = axial_offset - half_length;
            parameters[1] = half_length + axial_offset;
            return 2;
        }
        parameters[0] = -axial_offset - half_length;
        parameters[1] = half_length - axial_offset;
        return 2;
    }
    auto const first_direction = dot(basis.first, *direction);
    auto const second_direction = dot(basis.second, *direction);
    if (absolute_axial_direction <= PERPENDICULAR_AXIS_LIMIT) {
        if (std::fabs(axial_offset) > half_length) {
            return 0;
        }
        auto const c = first_offset * first_offset + second_offset * second_offset - radius_squared;
        auto const b = first_offset * first_direction + second_offset * second_direction;
        auto const a = first_direction * first_direction + second_direction * second_direction;
        auto const discriminant = b * b + a * -c;
        if (discriminant < 0.0f) {
            return 0;
        }
        if (!(discriminant > PERPENDICULAR_AXIS_LIMIT)) {
            parameters[0] = -b / a;
            return 1;
        }
        auto const root = !(discriminant >= 0.0f) ? 0.0f : std::sqrt(discriminant);
        auto const inverse_a = 1.0f / a;
        auto const first_root = inverse_a * (-b - root);
        auto const second_root = inverse_a * (root - b);
        parameters[0] = first_root;
        parameters[1] = second_root;
        return 2;
    }
    auto const inverse_direction = 1.0f / axial_direction;
    auto const near_parameter = (-half_length - axial_offset) * inverse_direction;
    auto const near_first = near_parameter * first_direction + first_offset;
    auto const near_second = near_parameter * second_direction + second_offset;
    auto const near_second_squared = near_second * near_second;
    auto const near_distance = near_first * near_first + near_second_squared;
    std::int32_t count = 0;
    if (near_distance <= radius_squared) {
        parameters[0] = near_parameter;
        count = 1;
    }
    auto const far_parameter = (half_length - axial_offset) * inverse_direction;
    auto const far_first = far_parameter * first_direction + first_offset;
    auto const far_second = far_parameter * second_direction + second_offset;
    auto const far_second_squared = far_second * far_second;
    auto const far_distance = far_first * far_first + far_second_squared;
    if (far_distance <= radius_squared) {
        parameters[count] = far_parameter;
        if (near_distance <= radius_squared) {
            return sorted_parameter_pair(parameters);
        }
        count = 1;
    }
    auto const c = first_offset * first_offset + second_offset * second_offset - radius_squared;
    auto const b = first_offset * first_direction + second_offset * second_direction;
    auto const a = first_direction * first_direction + second_direction * second_direction;
    auto const discriminant = b * b + a * -c;
    if (discriminant < 0.0f) {
        return 0;
    }
    auto const ordered = near_parameter <= far_parameter;
    auto const lower = ordered ? near_parameter : far_parameter;
    auto const upper = ordered ? far_parameter : near_parameter;
    auto const within = [lower, upper](float value) { return lower <= value && value <= upper; };
    if (!(discriminant > PERPENDICULAR_AXIS_LIMIT)) {
        auto const root = -b / a;
        if (!within(root)) {
            return count;
        }
        parameters[count] = root;
        return count == 0 ? 1 : sorted_parameter_pair(parameters);
    }
    auto const root = !(discriminant >= 0.0f) ? 0.0f : std::sqrt(discriminant);
    auto const inverse_a = 1.0f / a;
    auto const first_root = inverse_a * (-b - root);
    if (within(first_root)) {
        parameters[count] = first_root;
        if (count != 0) {
            return sorted_parameter_pair(parameters);
        }
        count = 1;
    }
    auto const second_root = inverse_a * (root - b);
    if (!within(second_root)) {
        return count;
    }
    parameters[count] = second_root;
    return count == 0 ? 1 : sorted_parameter_pair(parameters);
}

bool point_within_cylinder(Vector3<float> const* point, Vector3<float> const* base, Vector3<float> const* axis, float radius, float length) {
    auto const basis = perpendicular_basis(*axis);
    Vector3<float> const offset = {.x = point->x - base->x, .y = point->y - base->y, .z = point->z - base->z};
    auto const first_offset = dot(basis.first, offset);
    auto const second_offset = dot(basis.second, offset);
    auto const axial_offset = std::fabs(dot(*axis, offset));
    auto const half_length = length * 0.5f;
    auto const within_length = axial_offset <= half_length;
    auto const radial_squared = first_offset * first_offset + second_offset * second_offset;
    auto const within_radius = radial_squared <= radius * radius;
    return within_length && within_radius;
}

std::int32_t intersect_line_cylinder(float radius, float extent, Vector3<float> const* origin, Vector3<float> const* direction,
                                     Vector3<float> const* axis_origin, Vector3<float> const* axis_direction, Vector3<float>* hits) {
    Vector3<float> const ray_origin = *origin;
    Vector3<float> const ray_direction = *direction;
    Cylinder const cylinder = {.base = *axis_origin, .axis = *axis_direction, .radius = radius, .length = extent};
    std::array<float, 2> parameters;
    auto const count = cylinder.intersect_ray(&ray_origin, &ray_direction, parameters.data());
    if (count < 1) {
        return 0;
    }
    std::array<Vector3<float>, 2> points;
    for (std::int32_t index = 0; index != count; ++index) {
        auto const parameter = parameters.data()[index];
        auto const scaled_z = parameter * ray_direction.z;
        auto const scaled_x = ray_direction.x * parameter;
        auto const scaled_y = ray_direction.y * parameter;
        points.data()[index] = {.x = scaled_x + ray_origin.x, .y = scaled_y + ray_origin.y, .z = scaled_z + ray_origin.z};
    }
    if (count >= 3) {
        return 0;
    }
    hits[0] = points[0];
    if (count != 2) {
        return 1;
    }
    hits[1] = points[1];
    return 2;
}
}
