#include "engine/get_vertex_pos_at.hpp"
#include "engine/mesh_get_vertex_pos_at.hpp"
#include "engine/graph_tools.hpp"

#include "engine/allege.hpp"
#include "engine/eigen_decomposition.hpp"
#include "engine/intersection.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/face_list.hpp"
#include "engine/standard_face.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/quaternion.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <vector>

namespace engine::GraphTools {
void include_in_bounds(Vector3<float> const& point, bool first_point, Vector3<float>& minimum, Vector3<float>& maximum, float margin) {
    if (first_point) {
        minimum = {.x = point.x - margin, .y = point.y - margin, .z = point.z - margin};
        maximum = {.x = point.x + margin, .y = point.y + margin, .z = point.z + margin};
        return;
    }
    if (point.x > maximum.x) {
        maximum.x = point.x;
    } else if (point.x < minimum.x) {
        minimum.x = point.x;
    }
    if (point.y > maximum.y) {
        maximum.y = point.y;
    } else if (point.y < minimum.y) {
        minimum.y = point.y;
    }
    if (point.z > maximum.z) {
        maximum.z = point.z;
    } else if (point.z < minimum.z) {
        minimum.z = point.z;
    }
}

void direction_from_angles(Vector3<float>& direction, float elevation, float azimuth) {
    auto horizontal = std::cos(elevation);
    auto unnormalized = Vector3<float>{
        .x = horizontal * std::sin(azimuth),
        .y = std::sin(elevation),
        .z = horizontal * -std::cos(azimuth),
    };
    auto magnitude = length(unnormalized);
    if (magnitude < small_magnitude_bound) {
        direction = {};
        return;
    }
    direction = unnormalized * (1.0f / magnitude);
}

template <typename Real>
void slerp_frames(Matrix4x3rm<Real>& frame, Matrix4x3rm<Real> const& from, Matrix4x3rm<Real> const& to, Real fraction) {
    Quaternion<Real> from_orientation;
    from_orientation.set_from_matrix(from);
    Quaternion<Real> to_orientation;
    to_orientation.set_from_matrix(to);
    Quaternion<Real> orientation;
    orientation.slerp_shortest(fraction, from_orientation, to_orientation);
    auto const remaining = Real{1} - fraction;
    auto const x = from.rows[0][3] * remaining + to.rows[0][3] * fraction;
    auto const y = from.rows[1][3] * remaining + to.rows[1][3] * fraction;
    auto const z = from.rows[2][3] * remaining + to.rows[2][3] * fraction;
    orientation.to_matrix(frame);
    frame.rows[0][3] = x;
    frame.rows[1][3] = y;
    frame.rows[2][3] = z;
}

bool triangle_angles(double side_a, double side_b, double side_c, double& angle_a, double& angle_b, double& angle_c) {
    constexpr auto SMALLEST_PRODUCT = 0x1p-22;
    auto const doubled_a = side_a + side_a;
    auto const product_ab = doubled_a * side_b;
    if (product_ab < SMALLEST_PRODUCT) {
        return false;
    }
    auto const square_a = side_a * side_a;
    auto const square_b = side_b * side_b;
    auto const square_c = side_c * side_c;
    auto const cosine_c = (square_a + square_b - square_c) / product_ab;
    if (std::fabs(cosine_c) > 1.0) {
        return false;
    }
    angle_c = std::acos(cosine_c);
    auto const product_bc = (side_b + side_b) * side_c;
    if (product_bc < SMALLEST_PRODUCT) {
        return false;
    }
    auto const cosine_a = (square_b + square_c - square_a) / product_bc;
    if (std::fabs(cosine_a) > 1.0) {
        return false;
    }
    angle_a = std::acos(cosine_a);
    auto const product_ac = doubled_a * side_c;
    if (product_ac < SMALLEST_PRODUCT) {
        return false;
    }
    auto const cosine_b = (square_a + square_c - square_b) / product_ac;
    auto const valid = !(std::fabs(cosine_b) > 1.0);
    if (valid) {
        angle_b = std::acos(cosine_b);
    }
    return valid;
}

namespace {

constexpr float SMALLEST_HALF_EXTENT = 0x1p-22f;

void include_point(Vector3<float> const& point, Vector3<float>& minimum, Vector3<float>& maximum) {
    if (point.x > maximum.x) {
        maximum.x = point.x;
    } else if (point.x < minimum.x) {
        minimum.x = point.x;
    }
    if (point.y > maximum.y) {
        maximum.y = point.y;
    } else if (point.y < minimum.y) {
        minimum.y = point.y;
    }
    if (point.z > maximum.z) {
        maximum.z = point.z;
    } else if (point.z < minimum.z) {
        minimum.z = point.z;
    }
}

AxisAlignedBoundingBox bounding_box(std::size_t count, GetVertexPosAt const& source) {
    auto minimum = source.vertex_position_at(0);
    auto maximum = minimum;
    for (std::size_t index = 1; index < count; ++index) {
        include_point(source.vertex_position_at(index), minimum, maximum);
    }
    AxisAlignedBoundingBox bounds;
    bounds.set_from_minimum_and_maximum(minimum, maximum);
    return bounds;
}

float clamped_volume(Vector3<float> const& half_extents) {
    return std::fmax(half_extents.x, SMALLEST_HALF_EXTENT) * std::fmax(half_extents.y, SMALLEST_HALF_EXTENT) *
           std::fmax(half_extents.z, SMALLEST_HALF_EXTENT);
}

void set_axis_aligned(OrientedBoundingBox& box, AxisAlignedBoundingBox const& bounds) {
    box.center = bounds.center;
    box.half_extents = bounds.half_extents;
    box.axes = {
        Vector3<float>{.x = 1, .y = 0, .z = 0},
        Vector3<float>{.x = 0, .y = 1, .z = 0},
        Vector3<float>{.x = 0, .y = 0, .z = 1},
    };
}

bool is_usable_axis_component(float value) {
    return !(std::fabs(value) > 2.0f) && !std::isnan(value);
}

float fit_extent_along(OrientedBoundingBox& box, Vector3<float> const& axis, std::size_t count, GetVertexPosAt const& source) {
    auto maximum = -std::numeric_limits<float>::max();
    auto minimum = std::numeric_limits<float>::max();
    for (auto index = count; index-- > 0;) {
        auto const projection = dot(axis, source.vertex_position_at(index) - box.center);
        if (projection > maximum) {
            maximum = projection;
        }
        if (projection < minimum) {
            minimum = projection;
        }
    }
    auto const middle = (maximum + minimum) * 0.5f;
    box.center = axis * middle + box.center;
    return (maximum - minimum) * 0.5f;
}

constexpr float HALF = 0.5f;
constexpr float CENTROID_DIVISOR = 3.0f;
constexpr float LARGEST_DIAGONAL_COMPONENT = 2.0f;

struct TriangleCorners {
    Vector3<float> first;
    Vector3<float> second;
    Vector3<float> third;
};

TriangleCorners corners_of_triangle(MeshBase const* mesh, GetVertexPosAt const& source, std::size_t index) {
    auto const* const triangle = mesh->node_container()->face(static_cast<std::int32_t>(index));
    TriangleCorners corners;
    corners.first = source.vertex_position_at(static_cast<std::size_t>(std::int64_t{triangle->vertices[0]}));
    corners.second = source.vertex_position_at(static_cast<std::size_t>(std::int64_t{triangle->vertices[1]}));
    corners.third = source.vertex_position_at(static_cast<std::size_t>(std::int64_t{triangle->vertices[2]}));
    return corners;
}

float sum_of_pair_products(std::array<float, 3> const& outer, std::array<float, 3> const& inner) {
    auto sum = 0.0f;
    for (std::size_t outer_index = 0; outer_index < outer.size(); ++outer_index) {
        for (std::size_t inner_index = 0; inner_index < inner.size(); ++inner_index) {
            auto const product = outer[outer_index] * inner[inner_index];
            sum = sum + product;
        }
    }
    return sum;
}

float fit_extent_ascending(OrientedBoundingBox& box, Vector3<float> const& axis, std::size_t count, GetVertexPosAt const& source) {
    auto maximum = -std::numeric_limits<float>::max();
    auto minimum = std::numeric_limits<float>::max();
    for (std::size_t index = 0; index < count; ++index) {
        auto const projection = dot(axis, source.vertex_position_at(index) - box.center);
        if (projection > maximum) {
            maximum = projection;
        }
        if (projection < minimum) {
            minimum = projection;
        }
    }
    auto const middle = (maximum + minimum) * HALF;
    box.center = axis * middle + box.center;
    return (maximum - minimum) * HALF;
}

void orient_third_axis(OrientedBoundingBox& box) {
    Vector3<float> normal;
    cross_dispatched(box.axes[0], box.axes[1], normal);
    if (dot(normal, box.axes[2]) < 0) {
        box.axes[2] = {.x = -box.axes[2].x, .y = -box.axes[2].y, .z = -box.axes[2].z};
    }
}

}

template <>
Vector3<float> VectorGetVertexPosAt<std::vector<Vertex>>::vertex_position_at(std::size_t index) const {
    return (*vertices)[index].position;
}

MeshGetVertexPosAt::MeshGetVertexPosAt(RefObject* source_mesh, Matrix4x3rm<float> const* matrix)
    : mesh(IntrusivePointer<MeshBase const>::retained(static_cast<MeshBase const*>(source_mesh))), transform(matrix) {
}

MeshGetVertexPosAt::~MeshGetVertexPosAt() = default;

Vector3<float> MeshGetVertexPosAt::vertex_position_at(std::size_t index) const {
    ASSERT(static_cast<std::size_t>(std::int64_t{mesh->get_vertex_count()}) > index);
    Vector3<float> position;
    mesh->get_vertex_position(index, &position);
    if (transform == nullptr) {
        return position;
    }
    Vector3<float> transformed;
    transform_point_matrix4x3rm_dispatched(*transform, position, transformed);
    return transformed;
}

Vector3<float> perpendicular_component(Vector3<float> const& vector, Vector3<float> const& axis, bool axis_normalized) {
    auto direction = axis;
    if (!axis_normalized) {
        auto const magnitude = length(direction);
        if (magnitude < small_magnitude_bound) {
            return {};
        }
        direction = direction * (1.0f / magnitude);
        if (magnitude == 0) {
            return {};
        }
    }
    Vector3<float> first_cross;
    cross_dispatched(vector, direction, first_cross);
    Vector3<float> second_cross;
    cross_dispatched(direction, first_cross, second_cross);
    return second_cross;
}

void get_scale(Matrix4x3rm<float> const& matrix, Vector3<float>& scale) {
    scale.x = length(Vector3<float>{.x = matrix.rows[0][0], .y = matrix.rows[1][0], .z = matrix.rows[2][0]});
    scale.y = length(Vector3<float>{.x = matrix.rows[0][1], .y = matrix.rows[1][1], .z = matrix.rows[2][1]});
    scale.z = length(Vector3<float>{.x = matrix.rows[0][2], .y = matrix.rows[1][2], .z = matrix.rows[2][2]});
}

void fit_oriented_box_to_points(OrientedBoundingBox& box, std::size_t count, GetVertexPosAt const& source) {
    if (count == 0) {
        box = {};
        return;
    }
    box.center = source.vertex_position_at(0);
    for (auto index = count - 1; index != 0; --index) {
        box.center = source.vertex_position_at(index) + box.center;
    }
    auto const inverse_count = static_cast<float>(1.0 / static_cast<double>(count));
    box.center = box.center * inverse_count;
    float xx = 0;
    float xy = 0;
    float xz = 0;
    float yy = 0;
    float yz = 0;
    float zz = 0;
    for (std::size_t index = 0; index < count; ++index) {
        auto const offset = source.vertex_position_at(index) - box.center;
        xx += offset.x * offset.x;
        xy += offset.x * offset.y;
        xz += offset.x * offset.z;
        yy += offset.y * offset.y;
        yz += offset.y * offset.z;
        zz += offset.z * offset.z;
    }
    EigenDecomposition decomposition;
    auto const scaled_xy = xy * inverse_count;
    auto const scaled_xz = xz * inverse_count;
    auto const scaled_yz = yz * inverse_count;
    decomposition.matrix[0][0] = xx * inverse_count;
    decomposition.matrix[0][1] = scaled_xy;
    decomposition.matrix[0][2] = scaled_xz;
    decomposition.matrix[1][0] = scaled_xy;
    decomposition.matrix[1][1] = yy * inverse_count;
    decomposition.matrix[1][2] = scaled_yz;
    decomposition.matrix[2][0] = scaled_xz;
    decomposition.matrix[2][1] = scaled_yz;
    decomposition.matrix[2][2] = zz * inverse_count;
    decomposition.decompose_symmetric3();
    for (std::size_t axis = 0; axis < box.axes.size(); ++axis) {
        box.axes[axis] = {.x = decomposition.matrix[0][axis], .y = decomposition.matrix[1][axis], .z = decomposition.matrix[2][axis]};
    }
    for (std::size_t row = 0; row < 3; ++row) {
        for (std::size_t column = 0; column < 3; ++column) {
            if (!is_usable_axis_component(decomposition.matrix[row][column])) {
                set_axis_aligned(box, bounding_box(count, source));
                return;
            }
        }
    }
    box.half_extents = {};
    box.half_extents.z = fit_extent_along(box, box.axes[2], count, source);
    box.half_extents.y = fit_extent_along(box, box.axes[1], count, source);
    box.half_extents.x = fit_extent_along(box, box.axes[0], count, source);
    Vector3<float> normal;
    cross_dispatched(box.axes[0], box.axes[1], normal);
    if (dot(normal, box.axes[2]) < 0) {
        box.axes[2] = {.x = -box.axes[2].x, .y = -box.axes[2].y, .z = -box.axes[2].z};
    }
}

void fit_oriented_box_to_triangles(OrientedBoundingBox& box, MeshBase const* mesh, std::size_t count, GetVertexPosAt const& source) {
    auto const triangle_total = mesh->node_container()->face_count();
    if (triangle_total == 0) {
        orient_third_axis(box);
        return;
    }
    bool oriented_fit = false;
    {
        std::vector<float> areas(static_cast<std::size_t>(triangle_total));
        auto const triangle_size = static_cast<std::size_t>(std::int64_t{triangle_total});
        double total_area = 0;
        Vector3<float> center_sum = {};
        float covariance_zz = 0;
        float covariance_xx = 0;
        float covariance_xy = 0;
        float covariance_xz = 0;
        float covariance_yy = 0;
        float covariance_yz = 0;
        Vector3<float> center = {};
        if (triangle_total >= 1) {
            for (std::size_t index = 0; index < triangle_size; ++index) {
                auto const corners = corners_of_triangle(mesh, source, index);
                auto const first_edge = Vector3<float>{
                    .x = corners.second.x - corners.first.x, .y = corners.second.y - corners.first.y, .z = corners.second.z - corners.first.z};
                auto const second_edge = Vector3<float>{
                    .x = corners.third.x - corners.first.x, .y = corners.third.y - corners.first.y, .z = corners.third.z - corners.first.z};
                Vector3<float> normal;
                cross_dispatched(first_edge, second_edge, normal);
                auto const area = length(normal) * HALF;
                areas[index] = area;
                total_area = total_area + static_cast<double>(area);
            }
            for (std::size_t index = 0; index < triangle_size; ++index) {
                areas[index] = static_cast<float>(static_cast<double>(areas[index]) / total_area);
            }
            for (std::size_t index = 0; index < triangle_size; ++index) {
                auto const corners = corners_of_triangle(mesh, source, index);
                auto const area = areas[index];
                auto const sum_x = (corners.first.x + corners.second.x) + corners.third.x;
                auto const sum_y = (corners.first.y + corners.second.y) + corners.third.y;
                auto const sum_z = (corners.first.z + corners.second.z) + corners.third.z;
                auto const weighted_x = area * sum_x;
                auto const weighted_y = sum_y * area;
                auto const weighted_z = sum_z * area;
                center_sum.x = center_sum.x + weighted_x;
                center_sum.y = center_sum.y + weighted_y;
                center_sum.z = center_sum.z + weighted_z;
            }
            center = {.x = center_sum.x / CENTROID_DIVISOR, .y = center_sum.y / CENTROID_DIVISOR, .z = center_sum.z / CENTROID_DIVISOR};
            for (std::size_t index = 0; index < triangle_size; ++index) {
                auto const corners = corners_of_triangle(mesh, source, index);
                auto const first = Vector3<float>{.x = corners.first.x - center.x, .y = corners.first.y - center.y, .z = corners.first.z - center.z};
                auto const second = Vector3<float>{.x = corners.second.x - center.x, .y = corners.second.y - center.y, .z = corners.second.z - center.z};
                auto const third = Vector3<float>{.x = corners.third.x - center.x, .y = corners.third.y - center.y, .z = corners.third.z - center.z};
                std::array<float, 3> const x_values = {first.x, second.x, third.x};
                std::array<float, 3> const y_values = {first.y, second.y, third.y};
                std::array<float, 3> const z_values = {first.z, second.z, third.z};
                auto const area = areas[index];
                auto const sum_xy = sum_of_pair_products(x_values, y_values);
                auto const sum_xz = sum_of_pair_products(x_values, z_values);
                auto const sum_yy = sum_of_pair_products(y_values, y_values);
                auto const sum_yz = sum_of_pair_products(y_values, z_values);
                auto const sum_zz = sum_of_pair_products(z_values, z_values);
                auto const sum_xx = sum_of_pair_products(x_values, x_values);
                auto const weighted_xy = sum_xy * area;
                auto const weighted_xz = sum_xz * area;
                auto const weighted_yy = sum_yy * area;
                auto const weighted_yz = sum_yz * area;
                auto const weighted_zz = sum_zz * area;
                auto const weighted_xx = sum_xx * area;
                covariance_xy = covariance_xy + weighted_xy;
                covariance_xz = covariance_xz + weighted_xz;
                covariance_yy = covariance_yy + weighted_yy;
                covariance_yz = covariance_yz + weighted_yz;
                covariance_zz = covariance_zz + weighted_zz;
                covariance_xx = covariance_xx + weighted_xx;
            }
        }
        box.center = center;
        EigenDecomposition decomposition;
        auto const divisor = static_cast<float>(triangle_total) * 12.0f;
        auto const xx = covariance_xx / divisor;
        auto const xy = covariance_xy / divisor;
        auto const xz = covariance_xz / divisor;
        auto const yy = covariance_yy / divisor;
        auto const yz = covariance_yz / divisor;
        auto const zz = covariance_zz / divisor;
        decomposition.matrix[0][0] = xx;
        decomposition.matrix[0][1] = xy;
        decomposition.matrix[0][2] = xz;
        decomposition.matrix[1][0] = xy;
        decomposition.matrix[1][1] = yy;
        decomposition.matrix[1][2] = yz;
        decomposition.matrix[2][0] = xz;
        decomposition.matrix[2][1] = yz;
        decomposition.matrix[2][2] = zz;
        decomposition.decompose_symmetric3();
        for (std::size_t axis = 0; axis < box.axes.size(); ++axis) {
            box.axes[axis] = {.x = decomposition.matrix[0][axis], .y = decomposition.matrix[1][axis], .z = decomposition.matrix[2][axis]};
        }
        bool has_unordered_component = false;
        for (std::size_t row = 0; row < 3; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                if (std::isnan(decomposition.matrix[row][column])) {
                    has_unordered_component = true;
                }
            }
        }
        if (has_unordered_component || std::fabs(decomposition.matrix[0][0]) > LARGEST_DIAGONAL_COMPONENT ||
            std::fabs(decomposition.matrix[1][1]) > LARGEST_DIAGONAL_COMPONENT ||
            std::fabs(decomposition.matrix[2][2]) > LARGEST_DIAGONAL_COMPONENT) {
            AxisAlignedBoundingBox bounds = {};
            if (count != 0) {
                bounds = bounding_box(count, source);
            }
            set_axis_aligned(box, bounds);
        } else {
            box.half_extents = {};
            box.half_extents.x = fit_extent_ascending(box, box.axes[0], count, source);
            box.half_extents.y = fit_extent_ascending(box, box.axes[1], count, source);
            box.half_extents.z = fit_extent_ascending(box, box.axes[2], count, source);
            oriented_fit = true;
        }
    }
    if (oriented_fit) {
        orient_third_axis(box);
    }
}

void fit_oriented_box(OrientedBoundingBox& box, std::size_t count, GetVertexPosAt const& source, MeshBase const* mesh) {
    if (count == 0) {
        box = {};
        return;
    }
    auto const bounds = bounding_box(count, source);
    auto const bounds_volume = clamped_volume(bounds.half_extents);
    fit_oriented_box_to_points(box, count, source);
    auto box_volume = clamped_volume(box.half_extents);
    if (mesh != nullptr) {
        OrientedBoundingBox candidate;
        fit_oriented_box_to_triangles(candidate, mesh, count, source);
        auto const candidate_volume = clamped_volume(candidate.half_extents);
        if (candidate_volume < box_volume) {
            box = candidate;
            box_volume = candidate_volume;
        }
    }
    if (bounds_volume < box_volume) {
        set_axis_aligned(box, bounds);
    }
}

template void slerp_frames<float>(Matrix4x3rm<float>& frame, Matrix4x3rm<float> const& from, Matrix4x3rm<float> const& to, float fraction);
template void slerp_frames<double>(Matrix4x3rm<double>& frame, Matrix4x3rm<double> const& from, Matrix4x3rm<double> const& to, double fraction);
}

namespace engine {
void perpendicular(Vector3<float> const& vector, bool normalized, Vector3<float>& result) {
    constexpr float DOMINANCE_MARGIN = 0.1f;
    auto direction = vector;
    if (!normalized) {
        auto const magnitude = length(direction);
        if (magnitude < small_magnitude_bound) {
            result = {};
            return;
        }
        direction = direction * (1.0f / magnitude);
        if (!(magnitude > small_magnitude_bound)) {
            result = {};
            return;
        }
    }
    auto const absolute_x = std::fabs(direction.x);
    auto const absolute_y = std::fabs(direction.y);
    auto const y_dominates = absolute_y > absolute_x + DOMINANCE_MARGIN;
    auto const largest = y_dominates ? absolute_y : absolute_x;
    Vector3<float> axis;
    if (std::fabs(direction.z) > largest + DOMINANCE_MARGIN) {
        axis.x = 1;
    } else if (y_dominates) {
        axis.z = 1;
    } else {
        axis.y = 1;
    }
    result = axis;
    Vector3<float> first_cross;
    cross_dispatched(result, direction, first_cross);
    Vector3<float> second_cross;
    cross_dispatched(direction, first_cross, second_cross);
    result = engine::normalized(second_cross);
}
}

namespace engine::GraphTools {
template <typename Component>
void frustum_corners(std::array<Vector3<Component>, 8>& corners, Matrix4x4<Component> const& inverse_view_projection) {
    constexpr std::array<Vector4<Component>, 8> UNIT_CORNERS = {{
        {.x = -1, .y = -1, .z = -1, .w = 1},
        {.x = 1, .y = -1, .z = -1, .w = 1},
        {.x = -1, .y = 1, .z = -1, .w = 1},
        {.x = 1, .y = 1, .z = -1, .w = 1},
        {.x = -1, .y = -1, .z = 1, .w = 1},
        {.x = 1, .y = -1, .z = 1, .w = 1},
        {.x = -1, .y = 1, .z = 1, .w = 1},
        {.x = 1, .y = 1, .z = 1, .w = 1},
    }};
    std::array<Vector4<Component>, 8> projected;
    for (std::size_t index = 0; index < projected.size(); ++index) {
        projected[index] = inverse_view_projection * UNIT_CORNERS[index];
    }
    for (std::size_t index = 0; index < projected.size(); ++index) {
        auto const& corner = projected[index];
        corners[index] = {.x = corner.x / corner.w, .y = corner.y / corner.w, .z = corner.z / corner.w};
    }
}

template void frustum_corners<float>(std::array<Vector3<float>, 8>& corners, Matrix4x4<float> const& inverse_view_projection);
template void frustum_corners<double>(std::array<Vector3<double>, 8>& corners, Matrix4x4<double> const& inverse_view_projection);

void fit_bounding_sphere(Vector4<float>& center_and_radius, std::size_t count, GetVertexPosAt const& source) {
    if (count == 0) {
        center_and_radius = {};
        return;
    }
    auto sum = source.vertex_position_at(0);
    for (std::size_t index = 1; index < count; ++index) {
        auto const point = source.vertex_position_at(index);
        sum = {.x = sum.x + point.x, .y = sum.y + point.y, .z = sum.z + point.z};
    }
    auto const factor = 1.0f / static_cast<float>(count);
    Vector3<float> const center = {.x = factor * sum.x, .y = factor * sum.y, .z = factor * sum.z};
    center_and_radius.x = center.x;
    center_and_radius.y = center.y;
    center_and_radius.z = factor * sum.z;
    auto largest = 0.0f;
    for (std::size_t index = 0; index < count; ++index) {
        auto const point = source.vertex_position_at(index);
        auto const delta_x = point.x - center.x;
        auto const delta_y = point.y - center.y;
        auto const delta_z = point.z - center.z;
        auto const squared_y = delta_y * delta_y;
        auto const planar = delta_x * delta_x + squared_y;
        auto const squared = delta_z * delta_z + planar;
        largest = squared > largest ? squared : largest;
    }
    center_and_radius.w = std::sqrt(largest);
}
}
