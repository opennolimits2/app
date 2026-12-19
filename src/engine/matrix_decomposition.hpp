#pragma once

#include "engine/matrix4x4.hpp"
#include "engine/quaternion.hpp"
#include "engine/vector.hpp"

namespace engine {

void decompose_matrix4x4(Matrix4x4<float> const& matrix, Quaternion<float>& rotation, Vector3<float>& scale, Vector3<float>& translation);
void compose_matrix4x4(Quaternion<float> const& rotation, Vector3<float> const& scale, Vector3<float> const& translation, Matrix4x4<float>& matrix);

}
