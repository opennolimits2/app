#include "engine/game_object.hpp"
#include "engine/node.hpp"
#include "engine/node_runtime_cache_node.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/axis_angle.hpp"
#include "nolimits/lua/engine_access.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_element_transform.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_instance_element_state.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

namespace {
constexpr auto UNITY_SCALE = 1.0f;
constexpr auto MINIMUM_AXIS_LENGTH = 0x1p-22f;
constexpr auto MINIMUM_SCALE = 0x1p-22f;

void mark_element_states_created(SceneObjectInstance* instance) {
    instance->element_states_created = true;
}

void mark_script_transform_changed(SceneObjectInstance* instance) {
    instance->script_transform_changed = true;
    if (!instance->update_queued) {
        instance->update_queued = true;
        queue_scene_object_instance_update(instance);
    }
}

}

float SceneObjectInstance::snapped_scale(float value) {
    auto const magnitude = std::fabs(value);
    auto const distance = std::fabs(magnitude + -1.0f);
    auto const tiny = value < 0 ? -MINIMUM_SCALE : MINIMUM_SCALE;
    auto const unit = value < 0 ? -1.0f : 1.0f;
    if (distance < 0x1p-12f) {
        return unit;
    }
    if (magnitude < MINIMUM_SCALE) {
        return tiny;
    }
    return value;
}

void SceneObjectInstanceElementState::initialize_rotation_state(SceneObjectInstance* instance, engine::Node* node) {
    rotation_changed = true;
    mark_element_states_created(instance);
    if (static_cast<std::int32_t>(node->rotation_keys.size()) >= 1) {
        rest_rotation = node->rotation_keys[0].key;
    } else {
        rest_rotation.set(0.0f, {.x = UNITY_SCALE, .y = 0, .z = 0});
    }
    rotation = rest_rotation;
    script_rotation_axis = {.x = UNITY_SCALE, .y = 0, .z = 0};
    script_rotation_angle = 0;
    engine::NodeCache cache;
    {
        auto const reference = cache.acquire(node);
        reference->update(0.0);
        reference->world.invert_affine_into(inverse_rest_matrix);
        auto const& key = rest_rotation;
        if (key.angle != 0 && (key.axis.x != 0 || key.axis.y != 0 || key.axis.z != 0)) {
            engine::Matrix4x3rm<float> key_rotation;
            key.rotation.to_matrix(key_rotation);
            inverse_rest_matrix = key_rotation * inverse_rest_matrix;
        }
    }
}

void SceneObjectInstanceElementState::set_element_custom_parameter(engine::GameObject* object, std::uint32_t index, engine::Vector4<float> const& color) {
    auto const bit = 1U << index;
    if ((bit & custom_parameter_mask) == 0) {
        custom_parameter_mask = static_cast<std::uint16_t>(custom_parameter_mask | bit);
        custom_parameters[index] = {.x = 0, .y = 0, .z = 0, .w = UNITY_SCALE};
        object->custom_parameter(index, custom_parameters[index]);
    }
    object->set_custom_parameter(index, color);
}

void SceneObjectInstance::initialize_translation_state(SceneObjectInstanceElementState& state, engine::Node* node) {
    state.translation_changed = true;
    mark_element_states_created(this);
    if (static_cast<std::int32_t>(node->translation_keys.size()) >= 1) {
        state.rest_translation = node->translation_keys[0].value;
    } else {
        state.rest_translation = {};
    }
    state.translation = state.rest_translation;
    state.script_translation = {};
}

void SceneObjectInstance::initialize_scale_state(SceneObjectInstanceElementState& state, engine::Node* node) {
    state.scale_changed = true;
    mark_element_states_created(this);
    if (static_cast<std::int32_t>(node->scale_keys.size()) >= 1) {
        state.rest_scale = node->scale_keys[0].value;
    } else {
        state.rest_scale = {.x = UNITY_SCALE, .y = UNITY_SCALE, .z = UNITY_SCALE};
    }
    state.scale = state.rest_scale;
    state.script_scale = {.x = UNITY_SCALE, .y = UNITY_SCALE, .z = UNITY_SCALE};
}

void set_scene_object_element_visible(SceneObjectInstance* instance, std::int32_t element, bool visible) {
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(element));
    auto const element_count = instance->elements.size();
    if (element_count <= index) {
        return;
    }
    auto* const object = static_cast<engine::GameObject*>(instance->elements[index].get());
    if (object == nullptr) {
        return;
    }
    auto& states = instance->element_states;
    if (states.size() <= index) {
        states.resize(element_count);
    }
    auto& state = states[index];
    if (!state.visibility_changed) {
        state.visibility_changed = true;
        auto initially_shown = false;
        if (object->requested_render_layers != 0) {
            initially_shown = !has_flag(object->flags, engine::GameObjectFlag::hidden);
        }
        state.visible = initially_shown;
        if (initially_shown == visible) {
            return;
        }
    } else if (state.visible == visible) {
        return;
    }
    state.visible = visible;
    object->set_hidden(!visible);
}

void SceneObjectInstance::set_scene_object_element_translation(std::int32_t element, engine::Vector3<float> const& translation) {
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(element));
    auto* const node = mesh_node_at(index);
    if (node == nullptr) {
        return;
    }
    auto& state = element_state_at(index);
    if (!state.translation_changed) {
        initialize_translation_state(state, node);
    }
    auto const& current = state.script_translation;
    if (translation.x == current.x && translation.y == current.y && translation.z == current.z) {
        return;
    }
    mark_script_transform_changed(this);
    state.node_transform_pending = true;
    state.script_transformed = true;
    state.script_translation = translation;
    state.translation = {.x = state.rest_translation.x + translation.x,
                         .y = state.rest_translation.y + translation.y,
                         .z = state.rest_translation.z + translation.z};
}

void SceneObjectInstance::apply_script_rotation(SceneObjectInstanceElementState& state, engine::Node* node, AxisAngle const& rotation) {
    auto const length = std::sqrt(rotation.axis.x * rotation.axis.x + rotation.axis.y * rotation.axis.y + rotation.axis.z * rotation.axis.z);
    engine::Vector3<float> axis = {.x = UNITY_SCALE, .y = 0, .z = 0};
    auto angle = 0.0f;
    auto use_default = length < MINIMUM_AXIS_LENGTH;
    if (!use_default) {
        angle = rotation.angle;
        auto const inverse = 1.0f / length;
        axis = {.x = rotation.axis.x * inverse, .y = rotation.axis.y * inverse, .z = rotation.axis.z * inverse};
        use_default = length == 0;
    }
    if (use_default) {
        axis = {.x = UNITY_SCALE, .y = 0, .z = 0};
        angle = 0;
    }
    if (!state.rotation_changed) {
        state.initialize_rotation_state(this, node);
    }
    auto const& current = state.script_rotation_axis;
    if (axis.x == current.x && axis.y == current.y && axis.z == current.z && angle == state.script_rotation_angle) {
        return;
    }
    mark_script_transform_changed(this);
    state.node_transform_pending = true;
    state.script_transformed = true;
    state.script_rotation_axis = axis;
    state.script_rotation_angle = angle;
    auto const rotated = state.inverse_rest_matrix.rotate_vector(axis);
    auto const rotated_length = std::sqrt(rotated.x * rotated.x + rotated.y * rotated.y + rotated.z * rotated.z);
    if (rotated_length < MINIMUM_AXIS_LENGTH) {
        state.rotation = state.rest_rotation;
        return;
    }
    auto const rotated_inverse = 1.0f / rotated_length;
    engine::Vector3<float> const local_axis = {.x = rotated.x * rotated_inverse, .y = rotated.y * rotated_inverse, .z = rotated.z * rotated_inverse};
    auto const local_angle = rotated_length == 0 ? 0.0f : angle;
    if (state.rest_rotation.angle != 0 && local_angle != 0) {
        auto const half_angle = local_angle * 0.5f;
        auto const sine = std::sin(half_angle);
        auto const cosine = std::cos(half_angle);
        engine::Quaternion<float> const turned = {.x = sine * local_axis.x, .y = sine * local_axis.y, .z = local_axis.z * sine, .w = cosine};
        auto combined = turned.product(state.rest_rotation.rotation);
        combined.normalize();
        state.rotation.set_from_rotation(combined);
        return;
    }
    if (local_angle == 0) {
        state.rotation = state.rest_rotation;
        return;
    }
    state.rotation.set(local_angle, local_axis);
}

void SceneObjectInstance::set_scene_object_element_scale(std::int32_t element, engine::Vector3<float> const& scale) {
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(element));
    auto* const node = mesh_node_at(index);
    if (node == nullptr) {
        return;
    }
    auto& state = element_state_at(index);
    if (!state.scale_changed) {
        initialize_scale_state(state, node);
    }
    auto const x = engine::propagating_maximum(scale.x, MINIMUM_SCALE);
    auto const y = engine::propagating_maximum(scale.y, MINIMUM_SCALE);
    auto const z = engine::propagating_maximum(scale.z, MINIMUM_SCALE);
    auto const& current = state.script_scale;
    if (x == current.x && y == current.y && z == current.z) {
        return;
    }
    mark_script_transform_changed(this);
    state.node_transform_pending = true;
    state.script_transformed = true;
    state.script_scale ={.x = x, .y = y, .z = z};
    state.scale = {.x = snapped_scale(x * state.rest_scale.x), .y = snapped_scale(state.rest_scale.y * y), .z = snapped_scale(state.rest_scale.z * z)};
}

void SceneObjectInstance::set_scene_object_element_transform(std::int32_t element, SceneObjectElementTransform const& transform) {
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(element));
    auto* const node = mesh_node_at(index);
    if (node == nullptr) {
        return;
    }
    auto& state = element_state_at(index);
    if (!state.rotation_changed) {
        state.initialize_rotation_state(this, node);
    }
    auto const& rest = state.rest_rotation.rotation;
    engine::Quaternion<float> const inverse_rest = {.x = -rest.x, .y = -rest.y, .z = -rest.z, .w = rest.w};
    auto turned = transform.rotation.product(inverse_rest);
    turned.normalize();
    AxisAngle rotation;
    turned.to_axis_angle(rotation.axis, rotation.angle);
    auto transposed = state.inverse_rest_matrix;
    transposed.transpose_rotation();
    auto const rotated = transposed.rotate_vector(rotation.axis);
    auto const length = std::sqrt(rotated.x * rotated.x + rotated.y * rotated.y + rotated.z * rotated.z);
    engine::Vector3<float> axis = {.x = 0, .y = 0, .z = 0};
    auto angle = 0.0f;
    if (!(length < MINIMUM_AXIS_LENGTH)) {
        auto const inverse = 1.0f / length;
        axis = {.x = rotated.x * inverse, .y = rotated.y * inverse, .z = rotated.z * inverse};
        angle = rotation.angle;
    }
    auto const& current_axis = state.script_rotation_axis;
    if (!(axis.x == current_axis.x && axis.y == current_axis.y && axis.z == current_axis.z && angle == state.script_rotation_angle)) {
        mark_script_transform_changed(this);
        state.node_transform_pending = true;
        state.script_transformed = true;
        state.script_rotation_axis = axis;
        state.script_rotation_angle = angle;
        state.rotation.set_from_rotation(transform.rotation);
    }
    if (!state.translation_changed) {
        initialize_translation_state(state, node);
    }
    engine::Vector3<float> const translation_offset = {.x = transform.translation.x - state.rest_translation.x,
                                                     .y = transform.translation.y - state.rest_translation.y,
                                                     .z = transform.translation.z - state.rest_translation.z};
    auto const& current_translation = state.script_translation;
    if (!(translation_offset.x == current_translation.x && translation_offset.y == current_translation.y &&
          translation_offset.z == current_translation.z)) {
        state.script_translation = translation_offset;
        mark_script_transform_changed(this);
        state.node_transform_pending = true;
        state.script_transformed = true;
        state.translation = transform.translation;
    }
    if (!state.scale_changed) {
        initialize_scale_state(state, node);
    }
    auto const x = snapped_scale(transform.scale.x);
    auto const y = snapped_scale(transform.scale.y);
    auto const z = snapped_scale(transform.scale.z);
    engine::Vector3<float> const scale_factor = {.x = x / state.rest_scale.x, .y = y / state.rest_scale.y, .z = z / state.rest_scale.z};
    auto const& current_scale = state.script_scale;
    if (scale_factor.x == current_scale.x && scale_factor.y == current_scale.y && scale_factor.z == current_scale.z) {
        return;
    }
    state.script_scale = scale_factor;
    mark_script_transform_changed(this);
    state.node_transform_pending = true;
    state.script_transformed = true;
    state.scale = {.x = x, .y = y, .z = z};
}

}
