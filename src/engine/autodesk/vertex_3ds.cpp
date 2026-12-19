#include "engine/autodesk/vertex_3ds.hpp"

#include "engine/light.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/scalar_math.hpp"
#include "engine/scene_model_loading.hpp"

namespace engine {
autodesk::Vertex_3DS autodesk::Vertex_3DS::sample_corner(Matrix4x4<float> const& inverse) const {
    Vector3<float> transformed;
    transform_point_matrix4x4_dispatched(inverse, position, transformed);
    Vertex_3DS sample;
    sample.position.x = finite_or_zero(transformed.x);
    sample.position.y = finite_or_zero(transformed.y);
    sample.position.z = finite_or_zero(transformed.z);
    sample.texture_coordinate = texture_coordinate;
    sample.texture_coordinate.x = finite_or_zero(sample.texture_coordinate.x);
    sample.texture_coordinate.y = finite_or_zero(sample.texture_coordinate.y);
    return sample;
}
}
