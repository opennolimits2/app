#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/matrix.hpp"

namespace engine {

void normalize_plane(Plane<float>* plane);

Plane<float> transform_plane(Plane<float> const* plane, Matrix4x3rm<float> const* matrix);

}
