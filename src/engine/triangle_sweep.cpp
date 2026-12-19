#include "engine/triangle_sweep.hpp"

#include "engine/allege.hpp"
#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/collision_mesh.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/obb_intersection_object.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/scalar_math.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace engine {
namespace {

ProjectionRange projection_range(float first, float second, float third) {
    ProjectionRange range = {.low = first, .high = first};
    if (second < first) {
        range.low = second;
        if (third < second) {
            range.low = third;
        } else if (third > first) {
            range.high = third;
        }
        return range;
    }
    if (second > first) {
        range.high = second;
        if (third < first) {
            range.low = third;
        } else if (third > second) {
            range.high = third;
        }
        return range;
    }
    if (third < first) {
        range.low = third;
    } else if (third > first) {
        range.high = third;
    }
    return range;
}

}

ProjectionRange Triangle::range_on(Vector3<float> const& axis) const {
    return projection_range(dot(axis, vertices[0]), dot(axis, vertices[1]), dot(axis, vertices[2]));
}

std::array<Vector3<float>, 3> Triangle::edges() const {
    return {vertices[1] - vertices[0], vertices[2] - vertices[1], vertices[0] - vertices[2]};
}

bool Triangle::sweep_axis(Triangle const* second, Vector3<float> const* axis, Vector3<float> const* relative_motion, float* entry_time, float* exit_time,
                          float maximum_distance) const {
    auto const first_range = range_on(*axis);
    auto const second_range = second->range_on(*axis);
    auto const speed = dot(*axis, *relative_motion);
    if (second_range.high < first_range.low) {
        if (speed <= 0) {
            return false;
        }
        auto const entering = (first_range.low - second_range.high) / speed;
        if (entering > *entry_time) {
            *entry_time = entering;
        }
        if (*entry_time > maximum_distance) {
            return false;
        }
        auto const leaving = (first_range.high - second_range.low) / speed;
        if (leaving < *exit_time) {
            *exit_time = leaving;
        }
        return !(*entry_time > *exit_time);
    }
    if (first_range.high < second_range.low) {
        if (speed >= 0) {
            return false;
        }
        auto const entering = (first_range.high - second_range.low) / speed;
        if (entering > *entry_time) {
            *entry_time = entering;
        }
        if (*entry_time > maximum_distance) {
            return false;
        }
        auto const leaving = (first_range.low - second_range.high) / speed;
        if (leaving < *exit_time) {
            *exit_time = leaving;
        }
        return !(*entry_time > *exit_time);
    }
    if (speed > 0) {
        auto const leaving = (first_range.high - second_range.low) / speed;
        if (leaving < *exit_time) {
            *exit_time = leaving;
        }
        return !(*entry_time > *exit_time);
    }
    if (speed < 0) {
        auto const leaving = (first_range.low - second_range.high) / speed;
        if (leaving < *exit_time) {
            *exit_time = leaving;
        }
        return !(*entry_time > *exit_time);
    }
    return true;
}

bool Triangle::sweep_hits_triangle(Vector3<float> const* first_direction, Triangle const* second, Vector3<float> const* second_direction,
                                   float* hit_time, float maximum_distance) const {
    auto const relative_motion = *second_direction - *first_direction;
    auto const first_edges = edges();
    auto const second_edges = second->edges();
    float entry_time = 0;
    float exit_time = std::numeric_limits<float>::max();
    auto const overlaps = [&](Vector3<float> const& axis) {
        return sweep_axis(second, &axis, &relative_motion, &entry_time, &exit_time, maximum_distance);
    };
    auto const first_normal = normalized_cross(first_edges[0], first_edges[1]);
    if (!overlaps(first_normal)) {
        return false;
    }
    auto const second_normal = normalized_cross(second_edges[0], second_edges[1]);
    auto const alignment =
        first_normal.x * second_normal.x + first_normal.y * second_normal.y + first_normal.z * second_normal.z;
    if (std::fabs(alignment) < 0.99999976f) {
        if (!overlaps(second_normal)) {
            return false;
        }
        for (auto const& second_edge : second_edges) {
            for (auto const& first_edge : first_edges) {
                if (!overlaps(normalized_cross(first_edge, second_edge))) {
                    return false;
                }
            }
        }
    } else {
        for (auto const& first_edge : first_edges) {
            if (!overlaps(normalized_cross(first_normal, first_edge))) {
                return false;
            }
        }
        for (auto const& second_edge : second_edges) {
            if (!overlaps(normalized_cross(second_normal, second_edge))) {
                return false;
            }
        }
    }
    *hit_time = entry_time;
    return true;
}

namespace {
constexpr std::size_t FRUSTUM_PLANE_COUNT = 6;

constexpr std::size_t CLIP_BUFFER_SIZE = 9;

constexpr std::int32_t MAXIMUM_CLIPPED_VERTICES = 10;

constexpr std::int32_t MAXIMUM_INTERSECTIONS = 1;
}

std::uint32_t Triangle::outside_planes(Plane<float> const* planes, Vector3<float> const& point) {
    std::uint32_t code = 0;
    for (std::size_t index = 0; index < FRUSTUM_PLANE_COUNT; ++index) {
        if (plane_distance(planes[index], point) < 0.0f) {
            code |= 1u << index;
        }
    }
    return code;
}

bool Triangle::clip_to_planes(Plane<float> const* planes, Vector3<float>* clipped_points, std::int32_t* clipped_count) const {
    if (clipped_count != nullptr) {
        *clipped_count = 0;
    }
    auto const first_code = outside_planes(planes, vertices[0]);
    auto const second_code = outside_planes(planes, vertices[1]);
    auto const third_code = outside_planes(planes, vertices[2]);
    if ((third_code & (second_code & first_code)) != 0) {
        return false;
    }
    auto remaining = third_code | (second_code | first_code);
    std::array<Vector3<float> const*, 3> initial = {&vertices[0], &vertices[1], &vertices[2]};
    Vector3<float> const* const* list = initial.data();
    std::int32_t count = 3;
    std::array<Vector3<float> const*, CLIP_BUFFER_SIZE * FRUSTUM_PLANE_COUNT + CLIP_BUFFER_SIZE> buffers;
    std::array<Vector3<float>, 12> pool;
    if (remaining != 0) {
        auto* next_vertex = pool.data();
        auto** output = buffers.data();
        std::size_t plane_index = 0;
        while (true) {
            if ((remaining & 1) != 0) {
                if (count - 1 < 0) {
                    return false;
                }
                auto const& plane = planes[plane_index];
                auto const* previous_vertex = list[count - 1];
                auto previous_distance = plane_distance(plane, *previous_vertex);
                std::int32_t intersections = 0;
                std::int32_t produced = 0;
                auto** write = output;
                for (std::int32_t position = 0; position < count; ++position) {
                    auto const* current = list[position];
                    auto const current_distance = plane_distance(plane, *current);
                    if (current_distance >= 0.0f) {
                        if (previous_distance >= 0.0f) {
                            *write++ = current;
                            ++produced;
                        } else {
                            if (intersections > MAXIMUM_INTERSECTIONS) {
                                return false;
                            }
                            ++intersections;
                            auto const difference = current_distance - previous_distance;
                            auto const fraction = difference != 0.0f ? current_distance / difference : 0.0f;
                            next_vertex->x = (previous_vertex->x - current->x) * fraction + current->x;
                            next_vertex->y = (previous_vertex->y - current->y) * fraction + current->y;
                            next_vertex->z = fraction * (previous_vertex->z - current->z) + current->z;
                            *write++ = next_vertex;
                            *write++ = current;
                            ++next_vertex;
                            produced += 2;
                        }
                    } else if (previous_distance >= 0.0f) {
                        if (intersections > MAXIMUM_INTERSECTIONS) {
                            return false;
                        }
                        ++intersections;
                        auto const difference = previous_distance - current_distance;
                        auto const fraction = difference != 0.0f ? previous_distance / difference : 0.0f;
                        next_vertex->x = (current->x - previous_vertex->x) * fraction + previous_vertex->x;
                        next_vertex->y = (current->y - previous_vertex->y) * fraction + previous_vertex->y;
                        next_vertex->z = fraction * (current->z - previous_vertex->z) + previous_vertex->z;
                        *write++ = next_vertex;
                        ++next_vertex;
                        produced += 1;
                    }
                    previous_vertex = current;
                    previous_distance = current_distance;
                }
                count = produced;
                if (count < 3) {
                    return false;
                }
                list = output;
                output += CLIP_BUFFER_SIZE;
            }
            auto const finished = remaining <= 1;
            remaining >>= 1;
            ++plane_index;
            if (finished) {
                break;
            }
        }
        if (count >= MAXIMUM_CLIPPED_VERTICES) {
            Tools::intern_error("invalid clipping");
        }
    }
    if (clipped_count != nullptr) {
        *clipped_count = count;
    }
    if (clipped_points == nullptr) {
        return true;
    }
    for (std::int32_t position = 0; position < count; ++position) {
        *clipped_points++ = *list[position];
    }
    return true;
}

namespace {
constexpr double CONTACT_TOLERANCE = 0.003175f;

constexpr double MINIMUM_EDGE_SINE = 0.5;

constexpr std::size_t MAXIMUM_PLANES = 26;

struct Range {
    double low;
    double high;
};

Range projection_range(double first, double second, double third) {
    Range range = {.low = first, .high = first};
    if (second > first) {
        range.high = second;
    } else if (second < first) {
        range.low = second;
    }
    if (third > range.high) {
        range.high = third;
    } else if (third < range.low) {
        range.low = third;
    }
    return range;
}

double nan_preserving_minimum(double value, double limit) {
    if (std::isnan(value)) {
        return value;
    }
    return value < limit ? value : limit;
}

struct PlaneList {
    std::array<Plane<double>, MAXIMUM_PLANES> planes;
    std::size_t count = 0;

    void add_unique(Plane<double> const& candidate) {
        for (std::size_t index = 0; index < count; ++index) {
            auto const& existing = planes[index];
            if (existing.normal.x == candidate.normal.x && existing.normal.y == candidate.normal.y && existing.normal.z == candidate.normal.z &&
                existing.offset == candidate.offset) {
                return;
            }
        }
        planes[count] = candidate;
        ++count;
    }
};

double project(Vector3<double> const& normal, Vector3<double> const& point) {
    auto const planar = normal.x * point.x + normal.y * point.y;
    return normal.z * point.z + planar;
}

void add_edge_planes(PlaneList& list, std::array<Vector3<double>, 3> const& vertices) {
    for (std::size_t edge = 0; edge < 3; ++edge) {
        auto const& from = vertices[edge];
        auto const& to = vertices[(edge + 1) % 3];
        auto const raw_x = from.x - to.x;
        auto const raw_y = from.y - to.y;
        auto const raw_z = from.z - to.z;
        auto const edge_length = std::sqrt(raw_x * raw_x + raw_y * raw_y + raw_z * raw_z);
        if (edge_length < MINIMUM_EDGE_SINE) {
            continue;
        }
        auto const edge_scale = 1.0 / edge_length;
        auto const unit_x = raw_x * edge_scale;
        auto const unit_y = raw_y * edge_scale;
        auto const unit_z = raw_z * edge_scale;
        if (unit_x == -1.0 || unit_x == 1.0 || unit_y == -1.0 || unit_y == 1.0 || unit_z == -1.0 || unit_z == 1.0) {
            continue;
        }
        for (std::size_t axis = 0; axis < 3; ++axis) {
            for (auto const sign : {-1.0, 1.0}) {
                std::array<double, 3> axis_vector = {0, 0, 0};
                axis_vector[axis] = sign;
                auto const cross_x = unit_y * axis_vector[2] + axis_vector[1] * -unit_z;
                auto const cross_y = unit_z * axis_vector[0] + axis_vector[2] * -unit_x;
                auto const cross_z = unit_x * axis_vector[1] + axis_vector[0] * -unit_y;
                auto const cross_length = std::sqrt(cross_x * cross_x + cross_y * cross_y + cross_z * cross_z);
                if (cross_length < negligible_magnitude<double>) {
                    continue;
                }
                auto const cross_scale = 1.0 / cross_length;
                Vector3<double> const normal = {.x = cross_x * cross_scale, .y = cross_y * cross_scale, .z = cross_z * cross_scale};
                if (cross_length < MINIMUM_EDGE_SINE) {
                    continue;
                }
                auto const planar = from.x * normal.x + from.y * normal.y;
                auto const origin = from.z * normal.z + planar;
                auto const offset = -from.z * normal.z - planar;
                auto supporting = true;
                for (auto const& vertex : vertices) {
                    if (project(normal, vertex) - origin > 0x1.9p-16) {
                        supporting = false;
                        break;
                    }
                }
                if (supporting) {
                    list.add_unique({.normal = normal, .offset = offset});
                }
            }
        }
    }
}
}

bool Triangle::overlaps_box(Matrix4x3rm<float> const* world, AxisAlignedBoundingBox const* box, Plane<float>* plane) const {
    auto placed = *this;
    if (world != nullptr) {
        for (std::size_t index = 0; index < placed.vertices.size(); ++index) {
            transform_point_matrix4x3rm_dispatched(*world, vertices[index], placed.vertices[index]);
        }
    }
    OrientedBoundingBox const oriented = {.center = box->center,
                                          .half_extents = box->half_extents,
                                          .axes = {{{.x = 1.0f, .y = 0.0f, .z = 0.0f}, {.x = 0.0f, .y = 1.0f, .z = 0.0f}, {.x = 0.0f, .y = 0.0f, .z = 1.0f}}}};
    if (!oriented.overlaps_triangle(&placed)) {
        return false;
    }
    plane->set_from_points(placed.vertices[0], placed.vertices[1], placed.vertices[2], true);
    return true;
}

bool Triangle::sweep_hits_box(Matrix4x3rm<float> const* world, AxisAlignedBoundingBox const* box, Vector3<float> const* direction, float* time,
                              Plane<float>* plane) const {
    std::array<Vector3<double>, 3> world_vertices;
    if (world != nullptr) {
        Matrix4x3rm<double> matrix;
        convert(*world, matrix);
        for (std::size_t index = 0; index < 3; ++index) {
            auto const& source = vertices[index];
            world_vertices[index] = matrix.transform_point({.x = source.x, .y = source.y, .z = source.z});
        }
    } else {
        for (std::size_t index = 0; index < 3; ++index) {
            auto const& source = vertices[index];
            world_vertices[index] = {.x = source.x, .y = source.y, .z = source.z};
        }
    }
    PlaneList list;
    list.planes[0].set_from_points(world_vertices[0], world_vertices[1], world_vertices[2], true);
    list.count = 1;
    auto const range_x = projection_range(world_vertices[0].x, world_vertices[1].x, world_vertices[2].x);
    auto const range_y = projection_range(world_vertices[0].y, world_vertices[1].y, world_vertices[2].y);
    auto const range_z = projection_range(world_vertices[0].z, world_vertices[1].z, world_vertices[2].z);
    list.add_unique({.normal = {.x = -1.0, .y = 0, .z = 0}, .offset = range_x.low});
    list.add_unique({.normal = {.x = 1.0, .y = 0, .z = 0}, .offset = -range_x.high});
    list.add_unique({.normal = {.x = 0, .y = -1.0, .z = 0}, .offset = range_y.low});
    list.add_unique({.normal = {.x = 0, .y = 1.0, .z = 0}, .offset = -range_y.high});
    list.add_unique({.normal = {.x = 0, .y = 0, .z = -1.0}, .offset = range_z.low});
    list.add_unique({.normal = {.x = 0, .y = 0, .z = 1.0}, .offset = -range_z.high});
    add_edge_planes(list, world_vertices);
    auto const& first = list.planes[0];
    auto const plane_count = list.count;
    list.planes[plane_count] = {.normal = {.x = -first.normal.x, .y = -first.normal.y, .z = -first.normal.z}, .offset = -first.offset};

    Vector3<double> const center = {.x = box->center.x, .y = box->center.y, .z = box->center.z};
    Vector3<double> const motion = {.x = direction->x, .y = direction->y, .z = direction->z};
    Vector3<double> const destination = {.x = center.x + motion.x, .y = center.y + motion.y, .z = center.z + motion.z};
    float const half_x = box->half_extents.x;
    float const half_y = box->half_extents.y;
    float const half_z = box->half_extents.z;
    float const negative_half_x = -half_x;
    float const negative_half_y = -half_y;
    float const negative_half_z = -half_z;

    auto entry_time = -1.0;
    auto exit_time = 1.0;
    std::int32_t best_index = -1;
    Vector3<double> best_normal;
    double best_offset = 0;
    for (std::size_t index = 0; index < plane_count + 1; ++index) {
        auto const& candidate = list.planes[index];
        auto const& normal = candidate.normal;
        double const reach_x = normal.x < 0 ? half_x : negative_half_x;
        double const reach_y = normal.y < 0 ? half_y : negative_half_y;
        double const reach_z = normal.z < 0 ? half_z : negative_half_z;
        auto const reach_y_product = normal.y * reach_y;
        auto const reach_partial = reach_x * normal.x + reach_y_product;
        auto const support = reach_z * normal.z + reach_partial;
        auto const adjusted_offset = candidate.offset + support;
        auto const start_planar = normal.x * center.x + normal.y * center.y;
        auto const start = normal.z * center.z + start_planar + adjusted_offset;
        auto const end_planar = normal.x * destination.x + destination.y * normal.y;
        auto const end = normal.z * destination.z + end_planar + adjusted_offset;
        if (start > 0) {
            if (end >= CONTACT_TOLERANCE || end >= start) {
                return false;
            }
        } else if (!std::isnan(start) && end <= 0) {
            continue;
        }
        auto const difference = start - end;
        if (start > end) {
            auto const entering = propagating_maximum((start + -CONTACT_TOLERANCE) / difference, 0.0);
            if (entering > entry_time) {
                best_index = static_cast<std::int32_t>(index);
                best_normal = normal;
                best_offset = adjusted_offset;
                entry_time = entering;
            }
        } else {
            auto const leaving = nan_preserving_minimum((start + CONTACT_TOLERANCE) / difference, 1.0);
            if (leaving < exit_time) {
                exit_time = leaving;
            }
        }
    }
    if (best_index == static_cast<std::int32_t>(plane_count) || best_index == -1) {
        return false;
    }
    plane->normal = {.x = static_cast<float>(best_normal.x), .y = static_cast<float>(best_normal.y), .z = static_cast<float>(best_normal.z)};
    plane->offset = static_cast<float>(best_offset);
    if (!(entry_time < exit_time)) {
        return false;
    }
    if (entry_time < 0) {
        return false;
    }
    *time = static_cast<float>(propagating_maximum(entry_time, 0.0));
    return true;
}
}
