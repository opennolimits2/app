#include "engine/plane.hpp"

#include "engine/intersection.hpp"

#include <cmath>

namespace engine {

void normalize_plane(Plane<float>* plane) {
    auto const x = plane->normal.x;
    auto const y = plane->normal.y;
    auto const z = plane->normal.z;
    auto const length = std::sqrt(x * x + y * y + z * z);
    if (length < small_magnitude_bound) {
        plane->normal.x = 0.0f;
        plane->normal.y = 0.0f;
        plane->normal.z = 0.0f;
        plane->offset = 0.0f;
        return;
    }
    auto const inverse_length = 1.0f / length;
    plane->normal.x = x * inverse_length;
    plane->normal.y = y * inverse_length;
    plane->normal.z = z * inverse_length;
    if (length == 0.0f) {
        plane->offset = 0.0f;
        return;
    }
    plane->offset = plane->offset / length;
}

Plane<float> transform_plane(Plane<float> const* plane, Matrix4x3rm<float> const* matrix) {
    auto const x = plane->normal.x;
    auto const y = plane->normal.y;
    auto const z = plane->normal.z;
    auto const& rows = matrix->rows;
    Plane<float> result;
    result.normal.x = x * rows[0][0] + y * rows[1][0] + z * rows[2][0];
    result.normal.y = x * rows[0][1] + y * rows[1][1] + z * rows[2][1];
    result.normal.z = x * rows[0][2] + y * rows[1][2] + z * rows[2][2];
    result.offset = plane->offset + (x * rows[0][3] + y * rows[1][3] + z * rows[2][3]);
    return result;
}

}
