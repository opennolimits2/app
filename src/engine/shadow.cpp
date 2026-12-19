#include "engine/shadow.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/program_environment.hpp"

#include "engine/perspective_shadow_map_manager.hpp"
#include "engine/shadow_matrices.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
namespace {
constexpr std::array<std::array<std::size_t, 4>, 6> FRUSTUM_FACES = {{
    {0, 1, 2, 3},
    {7, 6, 5, 4},
    {0, 3, 7, 4},
    {1, 5, 6, 2},
    {4, 5, 1, 0},
    {6, 7, 3, 2},
}};

Vector3<double> average_view_direction(std::vector<Vector3<double>> const& points, Vector3<double> const& eye) {
    Vector3<double> sum;
    for (auto const& point : points) {
        sum = sum + (point - eye);
    }
    return sum * (1 / length(sum));
}

Vector3<double> light_space_up(Vector3<double> const& direction, Vector3<double> const& light) {
    auto const left_x = light.y * direction.z + direction.y * -light.z;
    auto const left_y = light.x * direction.z + direction.x * -light.z;
    auto const left_z = -light.x * direction.y - direction.x * -light.y;
    auto const up_x = -left_y * light.z + light.y * left_z;
    auto const up_y = -left_x * light.z - light.x * left_z;
    auto const up_z = left_x * light.y + light.x * left_y;
    auto const up_inverse = 1 / std::sqrt(up_x * up_x + up_y * up_y + up_z * up_z);
    return {.x = up_x * up_inverse, .y = up_inverse * up_y, .z = up_z * up_inverse};
}

void transform_points(std::vector<Vector3<double>>& points, Matrix4x4<double> const& matrix) {
    for (auto& point : points) {
        point = matrix.transform_point_projective(point);
    }
}

CubicHull cubic_hull(std::vector<Vector3<double>> const& points) {
    return engine::cubic_hull(points.data(), static_cast<std::int32_t>(points.size()));
}
}

CubicHull cubic_hull(Vector3<double> const* points, std::int32_t count) {
    if (count < 1) {
        return {};
    }
    CubicHull hull = {.minimum = points[0], .maximum = points[0]};
    for (std::int32_t index = 1; index < count; ++index) {
        auto const& point = points[index];
        if (point.x < hull.minimum.x) {
            hull.minimum.x = point.x;
        }
        if (point.x > hull.maximum.x) {
            hull.maximum.x = point.x;
        }
        if (point.y < hull.minimum.y) {
            hull.minimum.y = point.y;
        }
        if (point.y > hull.maximum.y) {
            hull.maximum.y = point.y;
        }
        if (point.z < hull.minimum.z) {
            hull.minimum.z = point.z;
        }
        if (point.z > hull.maximum.z) {
            hull.maximum.z = point.z;
        }
    }
    return hull;
}

Matrix4x4<double> CubicHull::scale_translate_to_fit() const {
    auto const extent_x = maximum.x - minimum.x;
    auto const extent_y = maximum.y - minimum.y;
    auto const extent_z = maximum.z - minimum.z;
    return {.columns = {{
                {.x = 2 / extent_x, .y = 0, .z = 0, .w = 0},
                {.x = 0, .y = 2 / extent_y, .z = 0, .w = 0},
                {.x = 0, .y = 0, .z = 2 / extent_z, .w = 0},
                {.x = -(minimum.x + maximum.x) / extent_x, .y = -(minimum.y + maximum.y) / extent_y, .z = -(minimum.z + maximum.z) / extent_z, .w = 1},
            }}};
}

void ShadowMatrices::compute_perspective(std::vector<Vector3<double>>& points, Vector3<double> const& eye, Vector3<double> const& light,
                                         Vector3<double> const& view_direction, bool body_direction, double near) {
    auto light_space_points = points;
    auto const up = body_direction ? light_space_up(average_view_direction(points, eye), light) : light_space_up(view_direction, light);
    look_along(view, eye, light, up);
    transform_points(points, view);
    auto const hull = cubic_hull(points);
    auto const cosine = dot(view_direction, light);
    auto const sine = std::max(std::sqrt(1 - std::min(cosine * cosine, 1.0)), 1e-4);
    auto const factor = 1 / sine;
    auto const near_distance = factor * near;
    auto const depth = std::fabs(hull.maximum.y - hull.minimum.y);
    auto const far_distance = near_distance + depth * sine;
    auto const perspective_near = (near_distance + std::sqrt(near_distance * far_distance)) / sine;
    auto const perspective_far = depth + perspective_near;
    auto const offset = perspective_near - near;
    auto const position = Vector3<double>{
        .x = eye.x - offset * up.x,
        .y = eye.y - offset * up.y,
        .z = eye.z - offset * up.z,
    };
    look_along(view, position, light, up);
    auto const perspective_range = perspective_far - perspective_near;
    Matrix4x4<double> const perspective = {.columns = {{
                                               {.x = 1, .y = 0, .z = 0, .w = 0},
                                               {.x = 0, .y = (perspective_near + perspective_far) / perspective_range, .z = 0, .w = 1},
                                               {.x = 0, .y = 0, .z = 1, .w = 0},
                                               {.x = 0, .y = -2 * perspective_far * perspective_near / perspective_range, .z = 0, .w = 0},
                                           }}};
    Matrix4x4<double> light_projection;
    multiply_double_matrix4x4(perspective, view, light_projection);
    transform_points(light_space_points, light_projection);
    auto const fit = cubic_hull(light_space_points).scale_translate_to_fit();
    multiply_double_matrix4x4(fit, perspective, projection);
}

void PerspectiveShadowMapManager::compute_shadow_matrices(ShadowMatrices& matrices, std::array<Vector3<double>, 8> const& corners,
                                                          Vector3<double> const& eye, Vector3<double> const& light, Vector3<double> const& view,
                                                          bool perspective, bool body_direction, double near) {
    std::vector<Vector3<double>> points;
    {
        std::vector<std::vector<Vector3<double>>> frustum(FRUSTUM_FACES.size());
        for (std::size_t face = 0; face < FRUSTUM_FACES.size(); ++face) {
            auto& face_points = frustum[face];
            face_points.resize(FRUSTUM_FACES[face].size());
            for (std::size_t corner = 0; corner < FRUSTUM_FACES[face].size(); ++corner) {
                face_points[corner] = corners[FRUSTUM_FACES[face][corner]];
            }
        }
        std::size_t total = 0;
        for (auto const& polygon : frustum) {
            total += polygon.size();
        }
        points.reserve(total);
        for (auto const& polygon : frustum) {
            points.insert(points.end(), polygon.begin(), polygon.end());
        }
    }
    if (perspective) {
        matrices.compute_perspective(points, eye, light, view, body_direction, near);
    } else {
        if (body_direction) {
            look_along(matrices.view, eye, light, average_view_direction(points, eye));
        } else {
            look_along(matrices.view, eye, light, view);
        }
        transform_points(points, matrices.view);
        matrices.projection = cubic_hull(points).scale_translate_to_fit();
    }
    Matrix4x4<double> const flip_depth = {.columns = {{
                                              {.x = 1, .y = 0, .z = 0, .w = 0},
                                              {.x = 0, .y = 1, .z = 0, .w = 0},
                                              {.x = 0, .y = 0, .z = -1, .w = 0},
                                              {.x = 0, .y = 0, .z = 0, .w = 1},
                                          }}};
    auto const projection = matrices.projection;
    multiply_double_matrix4x4(flip_depth, projection, matrices.projection);
}

std::int32_t& cached_shadow_map_resolution() {
    static std::int32_t resolution = 0;
    return resolution;
}
}
