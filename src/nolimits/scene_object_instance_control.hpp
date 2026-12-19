#pragma once

#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/quaternion.hpp"
#include "engine/vector.hpp"

#include <cstdint>
#include <string>

namespace nolimits {

struct SceneObjectInstance;

void compose_scene_object_matrix(engine::Vector3<float> const& rotation, engine::Vector3<float> const& translation, engine::Vector3<float> const& scale,
                                 engine::Matrix4x4<float>& matrix);
void decompose_scene_object_matrix4x4(engine::Matrix4x4<float> const& matrix, engine::Vector3<float>& rotation, engine::Vector3<float>& translation,
                                      engine::Vector3<float>& scales);
void decompose_scene_object_matrix(engine::Matrix4x3rm<float> const& matrix, engine::Vector3<float>& rotation, engine::Vector3<float>& translation,
                                  engine::Vector3<float>& scales);

void set_scene_object_element_visible(SceneObjectInstance* instance, std::int32_t element, bool visible);
}
