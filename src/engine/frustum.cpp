#include "engine/frustum.hpp"
#include "engine/linear_algebra.hpp"

#include "engine/dynamic_draw.hpp"
#include "engine/graph_tools.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace engine {
void Frustum::compute_corners(Matrix4x4<float> const& inverse_view_projection) {
    GraphTools::frustum_corners<float>(corners, inverse_view_projection);
}

bool frustum_contains_point(Vector3<float> const* point, Frustum const* frustum) {
    for (auto const& plane : frustum->planes) {
        if (plane.normal.x * point->x + plane.normal.y * point->y + plane.normal.z * point->z + plane.offset < 0) {
            return false;
        }
    }
    return true;
}

bool Frustum::corners_against_planes(Frustum const* corner_frustum, bool* contained) const {
    std::uint32_t inside_planes = 0;
    for (std::size_t plane_index = planes.size(); plane_index-- != 0;) {
        auto const& plane = planes[plane_index];
        std::array<float, 8> distances;
        for (std::size_t corner_index = distances.size(); corner_index-- != 0;) {
            auto const& corner = corner_frustum->corners[corner_index];
            distances[corner_index] = plane.normal.z * corner.z + (plane.normal.x * corner.x + plane.normal.y * corner.y) + plane.offset;
        }
        auto straddles = false;
        for (std::size_t corner_index = distances.size() - 1; corner_index != 0; --corner_index) {
            if ((distances[corner_index] < 0) != (distances[corner_index - 1] < 0)) {
                straddles = true;
                break;
            }
        }
        if (straddles) {
            continue;
        }
        if (distances[0] < 0) {
            return false;
        }
        ++inside_planes;
    }
    *contained = inside_planes == 6;
    return true;
}

bool frusta_intersect(Frustum const* first, Frustum const* second) {
    bool contained;
    if (!first->corners_against_planes(second, &contained)) {
        return false;
    }
    if (contained) {
        return true;
    }
    return second->corners_against_planes(first, &contained);
}

void Frustum::draw_edges(DynamicDraw* draw) const {
    constexpr std::array<std::size_t, 24> EDGE_CORNERS = {0, 1, 2, 3, 4, 5, 6, 7, 0, 2, 1, 3, 4, 6, 5, 7, 0, 4, 1, 5, 2, 6, 3, 7};
    for (auto const corner : EDGE_CORNERS) {
        draw->vertex_at(&corners[corner].x);
    }
}

void Frustum::write_corner_points(std::span<Vector4<float>, 8> points) const {
    for (std::size_t index = 0; index < corners.size(); ++index) {
        auto const& corner = corners[index];
        points[index] = {.x = corner.x, .y = corner.y, .z = corner.z, .w = 1.0f};
    }
}

void Frustum::reset() {
    planes.fill({.normal = {.x = 1, .y = 0, .z = 0}, .offset = 0});
    corners.fill({});
}

void Frustum::compute_planes() {
    planes[0].set_from_points(corners[3], corners[0], corners[2], true);
    planes[5].set_from_points(corners[6], corners[4], corners[7], true);
    planes[1].set_from_points(corners[0], corners[4], corners[6], true);
    planes[2].set_from_points(corners[7], corners[5], corners[1], true);
    planes[3].set_from_points(corners[7], corners[2], corners[6], true);
    planes[4].set_from_points(corners[4], corners[0], corners[5], true);
}

bool Frustum::intersects_sphere(Vector4<float> const& sphere) const {
    for (std::size_t index = planes.size(); index-- > 0;) {
        auto const& plane = planes[index];
        auto const distance = plane.normal.x * sphere.x + plane.normal.y * sphere.y + plane.normal.z * sphere.z + plane.offset;
        if (distance < -sphere.w) {
            return false;
        }
    }
    return true;
}

bool point_inside_frustum(Vector3<float> const* point, Frustum const* frustum, float margin) {
    for (auto const& plane : frustum->planes) {
        auto const distance = plane.normal.x * point->x + plane.normal.y * point->y + plane.normal.z * point->z + plane.offset;
        if (distance < margin) {
            return false;
        }
    }
    return true;
}

void Frustum::transform_into(Matrix4x3rm<float> const& matrix, Frustum& result) const {
    for (std::size_t index = 0; index < corners.size(); ++index) {
        Vector3<float> corner;
        transform_point_matrix4x3rm_dispatched(matrix, corners[index], corner);
        result.corners[index] = corner;
    }
    result.compute_planes();
}
}
