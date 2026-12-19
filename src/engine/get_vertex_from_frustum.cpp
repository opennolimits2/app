#include "engine/get_vertex_from_frustum.hpp"

#include "engine/obb_intersection_object.hpp"
#include "engine/renderer.hpp"
#include "engine/scalar_math.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

namespace engine {
Vector3<float> GetVertexFromFrustum::vertex_position_at(std::size_t index) const {
    return frustum->corners[index];
}
}
