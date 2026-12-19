#pragma once

#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/quaternion.hpp"
#include "engine/vector.hpp"

namespace nolimits {
struct SceneObjectElementTransform {
    engine::Quaternion<float> rotation;
    engine::Vector3<float> scale;
    engine::Vector3<float> translation;

    void scene_object_element_transform_from_matrix(engine::Matrix4x4<float> const& matrix);
    void element_transform_to_matrix(engine::Matrix4x4<float>* matrix) const;
};
}
