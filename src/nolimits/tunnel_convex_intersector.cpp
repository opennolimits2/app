#include "nolimits/tunnel_convex_intersector.hpp"

#include "engine/allege.hpp"
#include "engine/face_list.hpp"
#include "engine/get_vertex_pos_at.hpp"
#include "engine/graph_tools.hpp"
#include "engine/intersection.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/scalar_math.hpp"
#include "engine/standard_mesh.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/tunnel_profile.hpp"
#include "nolimits/various_types.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <type_traits>
#include <vector>

namespace nolimits {

namespace {

constexpr auto MINIMUM_LENGTH = 0x1p-22f;
constexpr auto PLANE_TOLERANCE = 0.001f;

}

std::array<std::int32_t, 3> TunnelConvexIntersector::mesh_triangle_indices(engine::StandardMesh* mesh, std::int32_t index) {
    std::array<std::int32_t, 3> indices;
    mesh->node_container()->triangle(index, indices, nullptr);
    return indices;
}

engine::Vector3<float> TunnelConvexIntersector::mesh_vertex_position(engine::StandardMesh* mesh, std::int32_t index) {
    engine::Vector3<float> position;
    mesh->get_vertex_position(static_cast<std::uint32_t>(index), &position);
    return position;
}

namespace {

bool planes_match(engine::Plane<float> const& existing, engine::Plane<float> const& candidate) {
    if (std::fabs(existing.normal.x - candidate.normal.x) > PLANE_TOLERANCE) {
        return false;
    }
    if (std::fabs(existing.normal.y - candidate.normal.y) > PLANE_TOLERANCE) {
        return false;
    }
    if (std::fabs(existing.normal.z - candidate.normal.z) > PLANE_TOLERANCE) {
        return false;
    }
    return !(std::fabs(existing.offset - candidate.offset) > PLANE_TOLERANCE);
}

}

TunnelConvexIntersector::TunnelConvexIntersector(TunnelProfile const* profile, TunnelProfile const* cutout,
                                                     std::int32_t identifier_value, engine::Vector3<float> const* axis_start_point,
                                                     engine::Vector3<float> const* axis_end_point, float start_value, float end_value,
                                                     float total_value, TunnelType type_value) {
    identifier = identifier_value;
    type = type_value;
    std::vector<std::int32_t> plane_of_triangle;
    std::vector<engine::Plane<float>> unique_planes;
    {
        axis_start = *axis_start_point;
        axis_direction = *axis_end_point - *axis_start_point;
        start_distance = start_value;
        end_distance = end_value;
        total_distance = total_value;
        auto* const cutout_mesh = cutout->mesh.get();
        if (cutout_mesh != nullptr) {
            auto const triangle_total = static_cast<std::int32_t>(cutout_mesh->node_container()->triangle_count());
            ASSERT(triangle_total != INT32_MAX);
            plane_of_triangle.resize(static_cast<std::size_t>(static_cast<std::int64_t>(triangle_total)));
            for (std::int32_t triangle = 0; triangle < triangle_total; ++triangle) {
                auto const indices = mesh_triangle_indices(cutout_mesh, triangle);
                auto const first = mesh_vertex_position(cutout_mesh, indices[0]);
                auto const second = mesh_vertex_position(cutout_mesh, indices[1]);
                auto const third = mesh_vertex_position(cutout_mesh, indices[2]);
                engine::Plane<float> plane;
                plane.set_from_points(first, second, third, true);
                auto const length = std::sqrt(plane.normal.z * plane.normal.z + (plane.normal.x * plane.normal.x + plane.normal.y * plane.normal.y));
                if (!(length >= MINIMUM_LENGTH)) {
                    plane_of_triangle[triangle] = -1;
                    continue;
                }
                std::int32_t found = -1;
                for (std::size_t candidate = 0; candidate != unique_planes.size(); ++candidate) {
                    if (planes_match(unique_planes[candidate], plane)) {
                        found = static_cast<std::int32_t>(candidate);
                        break;
                    }
                }
                if (found == -1) {
                    unique_planes.push_back(plane);
                    found = static_cast<std::int32_t>(unique_planes.size() - 1);
                }
                plane_of_triangle[triangle] = found;
            }
        }
        auto* const profile_mesh = profile->mesh.get();
        if (profile_mesh != nullptr) {
            auto const profile_triangle_count = static_cast<std::int32_t>(profile_mesh->node_container()->triangle_count());
            triangles.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(profile_triangle_count)));
            for (std::int32_t triangle = 0; triangle < profile_triangle_count; ++triangle) {
                auto const indices = mesh_triangle_indices(profile_mesh, triangle);
                TunnelTriangle const corners = {.corners = {mesh_vertex_position(profile_mesh, indices[0]), mesh_vertex_position(profile_mesh, indices[1]),
                                                            mesh_vertex_position(profile_mesh, indices[2])}};
                triangles.emplace_back(corners);
            }
            auto const vertex_count = profile_mesh->get_vertex_count();
            for (std::int32_t index = 0; index < vertex_count; ++index) {
                auto const position = mesh_vertex_position(profile_mesh, index);
                auto known = false;
                for (auto const& existing : vertices) {
                    if (existing.x == position.x && existing.y == position.y && existing.z == position.z) {
                        known = true;
                        break;
                    }
                }
                if (!known) {
                    vertices.emplace_back(position);
                }
            }
            auto const plane_count = static_cast<std::int32_t>(unique_planes.size());
            planes.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(plane_count)));
            for (std::int32_t plane_index = 0; plane_index < plane_count; ++plane_index) {
                float normal_x_sum = 0;
                float normal_y_sum = 0;
                float normal_z_sum = 0;
                float centroid_x_sum = 0;
                float centroid_y_sum = 0;
                float centroid_z_sum = 0;
                float weight_sum = 0;
                for (std::size_t triangle = 0; triangle != plane_of_triangle.size(); ++triangle) {
                    if (plane_of_triangle[triangle] != plane_index) {
                        continue;
                    }
                    auto const indices = mesh_triangle_indices(profile_mesh, static_cast<std::int32_t>(triangle));
                    auto const first = mesh_vertex_position(profile_mesh, indices[0]);
                    auto const second = mesh_vertex_position(profile_mesh, indices[1]);
                    auto const third = mesh_vertex_position(profile_mesh, indices[2]);
                    engine::Vector3<float> const first_edge = {.x = second.x - third.x, .y = second.y - third.y, .z = second.z - third.z};
                    engine::Vector3<float> const second_edge = {.x = second.x - first.x, .y = second.y - first.y, .z = second.z - first.z};
                    engine::Vector3<float> normal;
                    engine::cross_dispatched(first_edge, second_edge, normal);
                    auto const weight = std::sqrt(normal.z * normal.z + (normal.x * normal.x + normal.y * normal.y));
                    auto const corner_sum_x = first.x + second.x + third.x;
                    auto const corner_sum_y = first.y + second.y + third.y;
                    auto const corner_sum_z = first.z + second.z + third.z;
                    auto const mean_x = corner_sum_x / 3.0f;
                    auto const mean_y = corner_sum_y / 3.0f;
                    auto const mean_z = corner_sum_z / 3.0f;
                    auto const weighted_x = weight * mean_x;
                    auto const weighted_y = weight * mean_y;
                    auto const weighted_z = weight * mean_z;
                    centroid_x_sum += weighted_x;
                    centroid_y_sum += weighted_y;
                    centroid_z_sum += weighted_z;
                    weight_sum += weight;
                    normal_x_sum += normal.x;
                    normal_y_sum += normal.y;
                    normal_z_sum += normal.z;
                }
                float unit_x = 0;
                float unit_y = 0;
                float unit_z = 0;
                auto const sum_length = std::sqrt(normal_z_sum * normal_z_sum + (normal_x_sum * normal_x_sum + normal_y_sum * normal_y_sum));
                if (!(sum_length < MINIMUM_LENGTH)) {
                    auto const inverse_length = 1.0f / sum_length;
                    unit_x = normal_x_sum * inverse_length;
                    unit_y = normal_y_sum * inverse_length;
                    unit_z = normal_z_sum * inverse_length;
                }
                auto const centroid_x = centroid_x_sum / weight_sum;
                auto const centroid_y = centroid_y_sum / weight_sum;
                auto const centroid_z = centroid_z_sum / weight_sum;
                auto const offset = -unit_z * centroid_z - (unit_x * centroid_x + centroid_y * unit_y);
                engine::Plane<float> const plane = {.normal = {.x = unit_x, .y = unit_y, .z = unit_z}, .offset = offset};
                planes.emplace_back(plane);
            }
        }
        MyGetVertexPositionAt source(this);
        engine::GraphTools::fit_bounding_sphere(bounding_sphere, vertices.size(), source);
        bounds.set_from_points(vertices.size(), &source);
        reaches_below_origin = (bounds.center.y - bounds.half_extents.y) < 0.0f;
    }
}

TunnelConvexIntersector::~TunnelConvexIntersector() = default;

namespace {
using engine::Vector3;

std::int32_t front_vertex_count(engine::Plane<float> const& plane, Vector3<float> const& first, Vector3<float> const& second,
                                Vector3<float> const& third) {
    auto const first_distance = plane.normal.x * first.x + plane.normal.y * first.y + plane.normal.z * first.z + plane.offset;
    std::int32_t count = first_distance >= 0.0f ? 1 : 0;
    auto const second_distance = plane.normal.x * second.x + plane.normal.y * second.y + plane.normal.z * second.z + plane.offset;
    count += second_distance >= 0.0f ? 1 : 0;
    auto const third_distance = plane.normal.x * third.x + plane.normal.y * third.y + plane.normal.z * third.z + plane.offset;
    return count + (third_distance >= 0.0f ? 1 : 0);
}
}

bool TunnelConvexIntersector::reaches_triangle(Vector3<float> const& first, Vector3<float> const& second, Vector3<float> const& third) const {
    auto const plane_count = planes.size();
    std::size_t crossing_count = 0;
    std::size_t clear_count = 0;
    for (auto const& plane : planes) {
        auto const count = front_vertex_count(plane, first, second, third);
        if (count == 3) {
            return false;
        }
        if (count != 0) {
            ++crossing_count;
        } else {
            ++clear_count;
        }
    }
    return clear_count == plane_count || crossing_count != 0;
}

engine::Vector3<float> TunnelConvexIntersector::MyGetVertexPositionAt::vertex_position_at(std::size_t index) const {
    auto const& vertices = intersector->vertices;
    auto const count = vertices.size();
    ASSERT_VECTOR_INDEX(index, count);
    return vertices[index];
}

bool TunnelConvexIntersector::contains(engine::Vector3<float> const& point, float& distance, float& remaining_distance) const {
    if (!bounds.is_point_inside(point)) {
        return false;
    }
    for (auto const& plane : planes) {
        if (plane.normal.x * point.x + plane.normal.y * point.y + plane.normal.z * point.z + plane.offset >= 0.0f) {
            return false;
        }
    }
    float parameter = 0;
    engine::squared_distance_to_segment(point, axis_start, axis_direction, parameter);
    auto const interpolated = start_distance * (1.0f - parameter) + parameter * end_distance;
    distance = interpolated;
    remaining_distance = std::fmax(total_distance - interpolated, 0.0f);
    return true;
}
}
