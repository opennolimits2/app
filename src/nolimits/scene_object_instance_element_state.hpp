#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/light.hpp"
#include "engine/matrix.hpp"
#include "engine/node.hpp"
#include "engine/node_cache.hpp"
#include "engine/node_runtime_cache_node.hpp"
#include "engine/rotation_key.hpp"
#include "engine/texture.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct SceneObjectInstance;

struct SceneObjectInstanceElementState {
    engine::RotationKey rest_rotation;
    engine::Vector3<float> rest_translation;
    engine::Vector3<float> rest_scale;
    engine::RotationKey rotation;
    engine::Vector3<float> translation;
    engine::Vector3<float> scale;
    engine::Vector3<float> script_rotation_axis = {.x = 1.0f, .y = 0.0f, .z = 0.0f};
    float script_rotation_angle = 0.0f;
    engine::Vector3<float> script_translation;
    engine::Vector3<float> script_scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
    engine::Matrix4x3rm<float> inverse_rest_matrix;
    std::array<engine::Vector4<float>, 16> custom_parameters;
    float rotation_angle = 0.0f;
    std::array<std::uint32_t, 4> slot_parameters = {};
    std::uint16_t custom_parameter_mask = 0;
    bool node_transform_pending = false;
    bool script_transformed = false;
    bool rotation_changed = false;
    bool translation_changed = false;
    bool scale_changed = false;
    bool visibility_changed = false;
    bool rotation_angle_changed = false;
    bool visible = true;
    bool animation_frame_reset = false;
    bool slot_parameters_changed = false;

    void initialize_rotation_state(SceneObjectInstance* instance, engine::Node* node);
    void set_element_custom_parameter(engine::GameObject* object, std::uint32_t index, engine::Vector4<float> const& color);
    bool settle_element_changes(bool& changed);
    void apply_pending_node_transform(engine::NodeRuntimeCacheNode* node) const;
};
}
