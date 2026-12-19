#include "nolimits/scene_object_element_transform.hpp"

#include "engine/matrix_decomposition.hpp"
#include "engine/node.hpp"
#include "nolimits/lua/engine_access.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"

namespace nolimits {
void SceneObjectElementTransform::scene_object_element_transform_from_matrix(engine::Matrix4x4<float> const& matrix) {
    engine::decompose_matrix4x4(matrix, rotation, scale, translation);
}

void SceneObjectElementTransform::element_transform_to_matrix(engine::Matrix4x4<float>* matrix) const {
    engine::compose_matrix4x4(rotation, scale, translation, *matrix);
}
}
