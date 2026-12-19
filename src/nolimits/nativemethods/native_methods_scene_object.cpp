#include "engine/matrix4x4.hpp"
#include "nolimits/nativemethods/native_methods.hpp"
#include "nolimits/lua/engine_access.hpp"
#include "engine/quaternion.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "engine/vector.hpp"
#include "engine/video_stream.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "nolimits/axis_angle.hpp"
#include "nolimits/scene_object_element_transform.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
SceneObjectInstance* scene_object_instance_for_entity(engine::nlvm::VMState* state, std::int32_t entity) {
    return static_cast<SceneObjectInstance*>(resolve_native_object(state, static_cast<std::uint32_t>(entity), scene_object_interface()));
}
}

namespace nolimits::nativemethods::com::nolimitscoaster {
namespace {
using engine::nlvm::NativeField;

constexpr std::uint32_t MAXIMUM_ENTITY_COLOR_INDEX = 15;
constexpr std::uint32_t MAXIMUM_VIDEO_STREAM_INDEX = 3;
using engine::nlvm::array_elements_word;

template <typename Action>
void with_instance(VMState* state, std::int32_t entity, Action&& action) {
    auto* instance = scene_object_instance_for_entity(state, entity);
    if (instance == nullptr) {
        return;
    }
    SimulationLock const lock;
    action(*instance);
}

struct ElementOfScript {
    std::int32_t entity = 0;
    std::int32_t element = 0;
};

template <typename Native>
ElementOfScript read_element(VMState* state, Native const& native, std::uint32_t handle) {
    auto const entity = state->native_get_int_field(handle, &native.entity);
    auto const element = state->native_get_int_field(handle, &native.element);
    return {.entity = entity, .element = element};
}

ElementOfScript read_light(VMState* state, SceneObjectLight const& native, std::uint32_t handle) {
    auto const entity = state->native_get_int_field(handle, &native.entity);
    auto const light = state->native_get_int_field(handle, &native.light);
    return {.entity = entity, .element = light};
}

template <auto field, auto script_field>
void get_transform_into(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObject>();
    auto const vector = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    if (vector == 0) {
        state->native_method = nullptr;
        return;
    }
    auto const entity = state->native_get_int_field(self, &native.entity);
    auto* instance = scene_object_instance_for_entity(state, entity);
    if (instance == nullptr) {
        state->set_object_field(vector, native.vector3f_fields.x.word, engine::Vector3<float>{.x = 0, .y = 0, .z = 0});
        state->native_method = nullptr;
        return;
    }
    {
        SimulationLock const lock;
        state->set_object_field(vector, native.vector3f_fields.x.word, instance->scripted ? instance->*script_field : instance->*field);
    }
    state->native_method = nullptr;
}

template <auto setter>
void set_transform_components(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObject>();
    auto const z = state->native_pop_float();
    auto const y = state->native_pop_float();
    auto const x = state->native_pop_float();
    engine::Vector3<float> const value{.x = x, .y = y, .z = z};
    auto const entity = state->native_get_int_field(state->native_pop_reference(), &native.entity);
    with_instance(state, entity, [&](SceneObjectInstance& instance) { (instance.*setter)(value); });
    state->native_method = nullptr;
}

template <auto setter>
void set_transform(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObject>();
    auto const vector = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    engine::nlvm::require_reference(state, vector);
    auto const value = state->object_field<engine::Vector3<float>>(vector, native.vector3f_fields.x.word);
    auto const entity = state->native_get_int_field(self, &native.entity);
    with_instance(state, entity, [&](SceneObjectInstance& instance) { (instance.*setter)(value); });
    state->native_method = nullptr;
}

template <typename Value, auto read>
Value read_instance(VMState* state, RuntimeMethod const* method) {
    auto const& native = method->native_object<SceneObject>();
    auto const entity = state->native_get_int_field(state->native_pop_reference(), &native.entity);
    Value value = 0;
    with_instance(state, entity, [&](SceneObjectInstance& instance) { value = read(instance); });
    return value;
}

template <auto setter>
void set_element_vector(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObjectElement>();
    auto const vector = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    engine::nlvm::require_reference(state, vector);
    auto const value = state->object_field<engine::Vector3<float>>(vector, native.vector3f_fields.x.word);
    auto const element = read_element(state, native, self);
    with_instance(state, element.entity, [&](SceneObjectInstance& instance) { (instance.*setter)(element.element, value); });
    state->native_method = nullptr;
}

template <auto setter>
void set_element_components(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObjectElement>();
    auto const z = state->native_pop_float();
    auto const y = state->native_pop_float();
    auto const x = state->native_pop_float();
    engine::Vector3<float> const value{.x = x, .y = y, .z = z};
    auto const element = read_element(state, native, state->native_pop_reference());
    with_instance(state, element.entity, [&](SceneObjectInstance& instance) { (instance.*setter)(element.element, value); });
    state->native_method = nullptr;
}

void get_light_color(VMState* state, RuntimeMethod const* method, bool linear) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObjectLight>();
    auto const vector = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    engine::nlvm::require_reference(state, vector);
    auto const light = read_light(state, native, self);
    engine::Vector3<float> color{.x = 0, .y = 0, .z = 0};
    with_instance(state, light.entity, [&](SceneObjectInstance& instance) { instance.light_color(light.element, &color, linear); });
    state->set_object_field(vector, native.vector3f_fields.x.word, color);
    state->native_method = nullptr;
}

template <auto setter, typename... Extra>
void set_light_vector(VMState* state, RuntimeMethod const* method, Extra... extra) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObjectLight>();
    auto const vector = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    engine::nlvm::require_reference(state, vector);
    auto const value = state->object_field<engine::Vector3<float>>(vector, native.vector3f_fields.x.word);
    auto const light = read_light(state, native, self);
    with_instance(state, light.entity, [&](SceneObjectInstance& instance) { (instance.*setter)(light.element, value, extra...); });
    state->native_method = nullptr;
}

void set_light_color_components(VMState* state, RuntimeMethod const* method, bool linear) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObjectLight>();
    auto const z = state->native_pop_float();
    auto const y = state->native_pop_float();
    auto const x = state->native_pop_float();
    engine::Vector3<float> const color{.x = x, .y = y, .z = z};
    auto const light = read_light(state, native, state->native_pop_reference());
    with_instance(state, light.entity,
                  [&](SceneObjectInstance& instance) { instance.set_scene_object_light_color(light.element, color, linear); });
    state->native_method = nullptr;
}
}

void scene_object_get_element_count(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const count =
        read_instance<std::int32_t, [](SceneObjectInstance const& instance) { return static_cast<std::int32_t>(instance.elements.size()); }>(state,
                                                                                                                                         method);
    state->native_push_int(count);
    state->native_method = nullptr;
}

void scene_object_get_light_count(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const count =
        read_instance<std::int32_t, [](SceneObjectInstance const& instance) { return static_cast<std::int32_t>(instance.lights.size()); }>(state,
                                                                                                                                       method);
    state->native_push_int(count);
    state->native_method = nullptr;
}

void scene_object_get_key_frame_animation_time(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const time = read_instance<double, [](SceneObjectInstance const& instance) { return instance.key_frame_animation_time(); }>(state, method);
    state->native_push_double(time);
    state->native_method = nullptr;
}

void scene_object_get_max_key_frame_animation_time(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const time =
        read_instance<double, [](SceneObjectInstance const& instance) { return instance.maximum_key_frame_animation_time(); }>(state, method);
    state->native_push_double(time);
    state->native_method = nullptr;
}

void scene_object_get_matrix_into(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObject>();
    auto const matrix = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    if (matrix == 0) {
        state->native_method = nullptr;
        return;
    }
    auto const entity = state->native_get_int_field(self, &native.entity);
    engine::Vector3<float> rotation{.x = 0, .y = 0, .z = 0};
    engine::Vector3<float> translation{.x = 0, .y = 0, .z = 0};
    engine::Vector3<float> scale{.x = 1, .y = 1, .z = 1};
    with_instance(state, entity, [&](SceneObjectInstance& instance) {
        if (instance.scripted) {
            translation = instance.script_translation;
            rotation = instance.script_rotation;
            scale = instance.script_scale;
            return;
        }
        translation = instance.translation;
        rotation = instance.rotation;
        scale = instance.scale;
    });
    auto const elements = state->object_words(matrix)[native.matrix_fields.elements.word];
    auto* const words = state->checked_object_words(elements) + array_elements_word;
    auto matrix_value = engine::nlvm::load_value<engine::Matrix4x4<float>>(words);
    compose_scene_object_matrix(rotation, translation, scale, matrix_value);
    engine::nlvm::store_value(words, matrix_value);
    state->native_method = nullptr;
}

void scene_object_get_rotation_into(VMState* state, RuntimeMethod const* method) {
    get_transform_into<&SceneObjectInstance::rotation, &SceneObjectInstance::script_rotation>(state, method);
}

void scene_object_get_scale_into(VMState* state, RuntimeMethod const* method) {
    get_transform_into<&SceneObjectInstance::scale, &SceneObjectInstance::script_scale>(state, method);
}

void scene_object_get_translation_into(VMState* state, RuntimeMethod const* method) {
    get_transform_into<&SceneObjectInstance::translation, &SceneObjectInstance::script_translation>(state, method);
}

void scene_object_set_elements_visible(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObject>();
    auto const visible = state->native_pop_int();
    auto const entity = state->native_get_int_field(state->native_pop_reference(), &native.entity);
    with_instance(state, entity, [&](SceneObjectInstance& instance) { instance.set_scene_object_elements_visible(visible != 0); });
    state->native_method = nullptr;
}

void scene_object_set_entity_color(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObject>();
    auto const vector = state->native_pop_reference();
    auto const entity = state->native_get_int_field(state->native_pop_reference(), &native.entity);
    engine::nlvm::require_reference(state, vector);
    auto const color = state->object_field<engine::Vector4<float>>(vector, native.vector4f_fields.x.word);
    with_instance(state, entity, [&](SceneObjectInstance& instance) { instance.set_scene_object_entity_color(0, color); });
    state->native_method = nullptr;
}

void scene_object_set_entity_color_at(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObject>();
    auto const vector = state->native_pop_reference();
    auto const index = state->native_pop_int();
    auto const self = state->native_pop_reference();
    if (static_cast<std::uint32_t>(index) > MAXIMUM_ENTITY_COLOR_INDEX) {
        state->native_method = nullptr;
        return;
    }
    auto const entity = state->native_get_int_field(self, &native.entity);
    engine::nlvm::require_reference(state, vector);
    auto const color = state->object_field<engine::Vector4<float>>(vector, native.vector4f_fields.x.word);
    with_instance(state, entity, [&](SceneObjectInstance& instance) { instance.set_scene_object_entity_color(index, color); });
    state->native_method = nullptr;
}

void scene_object_set_key_frame_animation_time(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObject>();
    auto const time = state->native_pop_double();
    auto const entity = state->native_get_int_field(state->native_pop_reference(), &native.entity);
    with_instance(state, entity, [&](SceneObjectInstance& instance) { instance.set_scene_object_key_frame_animation_time(time); });
    state->native_method = nullptr;
}

void scene_object_set_rotation_components(VMState* state, RuntimeMethod const* method) {
    set_transform_components<&SceneObjectInstance::set_script_rotation>(state, method);
}

void scene_object_set_rotation(VMState* state, RuntimeMethod const* method) {
    set_transform<&SceneObjectInstance::set_script_rotation>(state, method);
}

void scene_object_set_scale_components(VMState* state, RuntimeMethod const* method) {
    set_transform_components<&SceneObjectInstance::set_script_scale>(state, method);
}

void scene_object_set_scale(VMState* state, RuntimeMethod const* method) {
    set_transform<&SceneObjectInstance::set_script_scale>(state, method);
}

void scene_object_set_translation_components(VMState* state, RuntimeMethod const* method) {
    set_transform_components<&SceneObjectInstance::set_script_translation>(state, method);
}

void scene_object_set_translation(VMState* state, RuntimeMethod const* method) {
    set_transform<&SceneObjectInstance::set_script_translation>(state, method);
}

void scene_object_element_get_entity_color(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObjectElement>();
    auto const vector = state->native_pop_reference();
    auto const index = state->native_pop_int();
    auto const self = state->native_pop_reference();
    if (static_cast<std::uint32_t>(index) > MAXIMUM_ENTITY_COLOR_INDEX) {
        state->native_method = nullptr;
        return;
    }
    auto const element = read_element(state, native, self);
    engine::nlvm::require_reference(state, vector);
    auto color = state->object_field<engine::Vector4<float>>(vector, native.vector4f_fields.x.word);
    with_instance(state, element.entity,
                  [&](SceneObjectInstance& instance) { instance.scene_object_element_entity_color(element.element, index, color); });
    state->set_object_field(vector, native.vector4f_fields.x.word, color);
    state->native_method = nullptr;
}

void scene_object_element_set_autosprite_rotation_angle(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObjectElement>();
    auto const angle = state->native_pop_float();
    auto const element = read_element(state, native, state->native_pop_reference());
    with_instance(state, element.entity,
                  [&](SceneObjectInstance& instance) { instance.set_scene_object_element_autosprite_rotation_angle(element.element, angle); });
    state->native_method = nullptr;
}

void scene_object_element_set_entity_color(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObjectElement>();
    auto const vector = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    if (vector == 0) {
        state->native_method = nullptr;
        return;
    }
    auto const element = read_element(state, native, self);
    auto const color = state->object_field<engine::Vector4<float>>(vector, native.vector4f_fields.x.word);
    with_instance(state, element.entity,
                  [&](SceneObjectInstance& instance) { instance.set_scene_object_element_entity_color(element.element, 0, color); });
    state->native_method = nullptr;
}

void scene_object_element_set_entity_color_at(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObjectElement>();
    auto const vector = state->native_pop_reference();
    auto const index = state->native_pop_int();
    auto const self = state->native_pop_reference();
    if (vector == 0 || static_cast<std::uint32_t>(index) > MAXIMUM_ENTITY_COLOR_INDEX) {
        state->native_method = nullptr;
        return;
    }
    auto const element = read_element(state, native, self);
    auto const color = state->object_field<engine::Vector4<float>>(vector, native.vector4f_fields.x.word);
    with_instance(state, element.entity,
                  [&](SceneObjectInstance& instance) { instance.set_scene_object_element_entity_color(element.element, index, color); });
    state->native_method = nullptr;
}

void scene_object_element_set_matrix(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObjectElement>();
    auto const matrix = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    if (matrix == 0) {
        state->native_method = nullptr;
        return;
    }
    auto const element = read_element(state, native, self);
    auto const elements = state->object_words(matrix)[native.matrix_fields.elements.word];
    auto const matrix_value = engine::nlvm::load_value<engine::Matrix4x4<float>>(state->checked_object_words(elements) + array_elements_word);
    SceneObjectElementTransform transform;
    transform.scene_object_element_transform_from_matrix(matrix_value);
    with_instance(state, element.entity,
                  [&](SceneObjectInstance& instance) { instance.set_scene_object_element_transform(element.element, transform); });
    state->native_method = nullptr;
}

void scene_object_element_set_rotation_euler(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObjectElement>();
    auto const z = state->native_pop_float();
    auto const y = state->native_pop_float();
    auto const x = state->native_pop_float();
    auto const self = state->native_pop_reference();
    AxisAngle rotation;
    rotation.euler_rotation_to_axis_angle(x, y, z);
    auto const element = read_element(state, native, self);
    with_instance(state, element.entity,
                  [&](SceneObjectInstance& instance) { instance.set_scene_object_element_rotation(element.element, rotation); });
    state->native_method = nullptr;
}

void scene_object_element_set_rotation_axis_angle(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObjectElement>();
    auto const z = state->native_pop_float();
    auto const y = state->native_pop_float();
    auto const x = state->native_pop_float();
    auto const angle = state->native_pop_float();
    AxisAngle const rotation{.axis = {.x = x, .y = y, .z = z}, .angle = angle};
    auto const element = read_element(state, native, state->native_pop_reference());
    with_instance(state, element.entity,
                  [&](SceneObjectInstance& instance) { instance.set_scene_object_element_rotation(element.element, rotation); });
    state->native_method = nullptr;
}

void scene_object_element_set_scale(VMState* state, RuntimeMethod const* method) {
    set_element_vector<&SceneObjectInstance::set_scene_object_element_scale>(state, method);
}

void scene_object_element_set_scale_components(VMState* state, RuntimeMethod const* method) {
    set_element_components<&SceneObjectInstance::set_scene_object_element_scale>(state, method);
}

void scene_object_element_set_translation(VMState* state, RuntimeMethod const* method) {
    set_element_vector<&SceneObjectInstance::set_scene_object_element_translation>(state, method);
}

void scene_object_element_set_translation_components(VMState* state, RuntimeMethod const* method) {
    set_element_components<&SceneObjectInstance::set_scene_object_element_translation>(state, method);
}

void scene_object_element_set_texture_animation_index(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObjectElement>();
    auto const index = state->native_pop_int();
    auto const element = read_element(state, native, state->native_pop_reference());
    auto const animation_index = index < 0 ? 0 : index + 1;
    with_instance(state, element.entity, [&](SceneObjectInstance& instance) {
        instance.set_scene_object_element_texture_animation_index(element.element, animation_index);
    });
    state->native_method = nullptr;
}

void scene_object_element_set_visible(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObjectElement>();
    auto const visible = state->native_pop_int();
    auto const element = read_element(state, native, state->native_pop_reference());
    with_instance(state, element.entity,
                  [&](SceneObjectInstance& instance) { set_scene_object_element_visible(&instance, element.element, visible != 0); });
    state->native_method = nullptr;
}

void scene_object_light_get_color(VMState* state, RuntimeMethod const* method) {
    get_light_color(state, method, false);
}

void scene_object_light_get_color_linear(VMState* state, RuntimeMethod const* method) {
    get_light_color(state, method, true);
}

void scene_object_light_is_enabled(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObjectLight>();
    auto const light = read_light(state, native, state->native_pop_reference());
    std::int32_t enabled = 0;
    with_instance(state, light.entity,
                  [&](SceneObjectInstance& instance) { enabled = instance.scene_object_light_enabled(light.element) ? 1 : 0; });
    state->native_push_int(enabled);
    state->native_method = nullptr;
}

void scene_object_light_get_intensity(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObjectLight>();
    auto const light = read_light(state, native, state->native_pop_reference());
    float intensity = 0;
    with_instance(state, light.entity,
                  [&](SceneObjectInstance& instance) { intensity = instance.scene_object_light_intensity(light.element); });
    state->native_push_float(intensity);
    state->native_method = nullptr;
}

void scene_object_light_set_color(VMState* state, RuntimeMethod const* method) {
    set_light_vector<&SceneObjectInstance::set_scene_object_light_color>(state, method, false);
}

void scene_object_light_set_color_linear(VMState* state, RuntimeMethod const* method) {
    set_light_vector<&SceneObjectInstance::set_scene_object_light_color>(state, method, true);
}

void scene_object_light_set_color_components(VMState* state, RuntimeMethod const* method) {
    set_light_color_components(state, method, false);
}

void scene_object_light_set_color_linear_components(VMState* state, RuntimeMethod const* method) {
    set_light_color_components(state, method, true);
}

void scene_object_light_set_enabled(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObjectLight>();
    auto const enabled = state->native_pop_int();
    auto const light = read_light(state, native, state->native_pop_reference());
    with_instance(state, light.entity,
                  [&](SceneObjectInstance& instance) { instance.set_scene_object_light_enabled(light.element, enabled != 0); });
    state->native_method = nullptr;
}

void scene_object_light_set_position(VMState* state, RuntimeMethod const* method) {
    set_light_vector<&SceneObjectInstance::set_scene_object_light_position>(state, method);
}

void scene_object_light_set_spot_direction(VMState* state, RuntimeMethod const* method) {
    set_light_vector<&SceneObjectInstance::set_scene_object_light_spot_direction>(state, method);
}

void scene_object_light_set_spot_up_vector(VMState* state, RuntimeMethod const* method) {
    set_light_vector<&SceneObjectInstance::set_scene_object_light_spot_up_vector>(state, method);
}

namespace {
template <auto field, auto script_field>
void get_transform(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    auto const& native = method->native_object<SceneObject>();
    auto const self = state->native_get_this_reference();
    auto const result = native.vector3f_fields.create(state);
    auto* const target = state->checked_object_words(result.handle) + native.vector3f_fields.x.word;
    auto const entity = state->native_get_int_field(self.handle, &native.entity);
    auto* const instance = scene_object_instance_for_entity(state, entity);
    if (instance == nullptr) {
        engine::nlvm::store_value(target, engine::Vector3<float>{.x = 0, .y = 0, .z = 0});
    } else {
        SimulationLock const lock;
        engine::nlvm::store_value(target, instance->scripted ? instance->*script_field : instance->*field);
    }
    state->native_return_reference(result);
}

template <typename Native>
std::uint32_t* matrix_words(VMState* state, Native const& native, std::uint32_t handle) {
    auto const elements = state->checked_object_words(handle)[native.matrix_fields.elements.word];
    return state->checked_object_words(elements) + array_elements_word;
}
}

void scene_object_get_absolute_matrix(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    auto const& native = method->native_object<SceneObject>();
    auto const self = state->native_get_this_reference();
    auto const entity = state->native_get_int_field(self.handle, &native.entity);
    auto const result = native.matrix_fields.create(state);
    auto* const words = matrix_words(state, native, result.handle);
    auto matrix = engine::nlvm::load_value<engine::Matrix4x4<float>>(words);
    if (auto* const instance = scene_object_instance_for_entity(state, entity); instance != nullptr) {
        SimulationLock const lock;
        instance->absolute_matrix(&matrix);
    }
    engine::nlvm::store_value(words, matrix);
    state->native_return_reference(result);
}

void scene_object_get_matrix(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    auto const& native = method->native_object<SceneObject>();
    auto const self = state->native_get_this_reference();
    auto const entity = state->native_get_int_field(self.handle, &native.entity);
    auto const result = native.matrix_fields.create(state);
    auto* const words = matrix_words(state, native, result.handle);
    engine::Vector3<float> rotation{.x = 0, .y = 0, .z = 0};
    engine::Vector3<float> translation{.x = 0, .y = 0, .z = 0};
    engine::Vector3<float> scale{.x = 1, .y = 1, .z = 1};
    with_instance(state, entity, [&](SceneObjectInstance& instance) {
        if (instance.scripted) {
            translation = instance.script_translation;
            rotation = instance.script_rotation;
            scale = instance.script_scale;
            return;
        }
        translation = instance.translation;
        rotation = instance.rotation;
        scale = instance.scale;
    });
    auto matrix = engine::nlvm::load_value<engine::Matrix4x4<float>>(words);
    compose_scene_object_matrix(rotation, translation, scale, matrix);
    engine::nlvm::store_value(words, matrix);
    state->native_return_reference(result);
}

void scene_object_get_rotation(VMState* state, RuntimeMethod const* method) {
    get_transform<&SceneObjectInstance::rotation, &SceneObjectInstance::script_rotation>(state, method);
}

void scene_object_get_scale(VMState* state, RuntimeMethod const* method) {
    get_transform<&SceneObjectInstance::scale, &SceneObjectInstance::script_scale>(state, method);
}

void scene_object_get_translation(VMState* state, RuntimeMethod const* method) {
    get_transform<&SceneObjectInstance::translation, &SceneObjectInstance::script_translation>(state, method);
}

void scene_object_set_matrix(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObject>();
    auto const matrix = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    if (matrix == 0) {
        state->native_method = nullptr;
        return;
    }
    auto const entity = state->native_get_int_field(self, &native.entity);
    auto const elements = engine::nlvm::load_value<engine::Matrix4x4<float>>(matrix_words(state, native, matrix));
    engine::Vector3<float> rotation;
    engine::Vector3<float> translation;
    engine::Vector3<float> scale;
    decompose_scene_object_matrix4x4(elements, rotation, translation, scale);
    with_instance(state, entity, [&](SceneObjectInstance& instance) {
        instance.set_script_rotation(rotation);
        instance.set_script_translation(translation);
        instance.set_script_scale(scale);
    });
    state->native_method = nullptr;
}

void scene_object_element_get_absolute_matrix(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    auto const& native = method->native_object<SceneObjectElement>();
    auto const self = state->native_get_this_reference();
    auto const entity = state->native_get_int_field(self.handle, &native.entity);
    auto const element = state->native_get_int_field(self.handle, &native.element);
    auto const result = native.matrix_fields.create(state);
    auto* const words = matrix_words(state, native, result.handle);
    auto matrix = engine::nlvm::load_value<engine::Matrix4x4<float>>(words);
    auto* const instance = scene_object_instance_for_entity(state, entity);
    auto found = false;
    if (instance != nullptr) {
        SimulationLock const lock;
        found = instance->element_absolute_matrix(element, &matrix);
    }
    if (!found) {
        matrix = {};
    }
    engine::nlvm::store_value(words, matrix);
    state->native_return_reference(result);
}

void scene_object_element_get_matrix(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    auto const& native = method->native_object<SceneObjectElement>();
    auto const self = state->native_get_this_reference();
    auto const entity = state->native_get_int_field(self.handle, &native.entity);
    auto const element = state->native_get_int_field(self.handle, &native.element);
    SceneObjectElementTransform transform;
    auto found = false;
    if (auto* const instance = scene_object_instance_for_entity(state, entity); instance != nullptr) {
        SimulationLock const lock;
        found = instance->element_transform(element, &transform);
    }
    auto const result = native.matrix_fields.create(state);
    auto* const words = matrix_words(state, native, result.handle);
    auto matrix = engine::nlvm::load_value<engine::Matrix4x4<float>>(words);
    if (found) {
        transform.element_transform_to_matrix(&matrix);
    } else {
        matrix = {};
    }
    engine::nlvm::store_value(words, matrix);
    state->native_return_reference(result);
}

void scene_object_find_element_for_name(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObject>();
    auto const name_handle = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    auto const entity = state->native_get_int_field(self, &native.entity);
    std::string name;
    state->native_get_utf8_string(name_handle, &name);
    std::int32_t index = -1;
    with_instance(state, entity, [&](SceneObjectInstance& instance) { index = instance.element_index(name.c_str()); });
    state->native_push_int(index);
    state->native_method = nullptr;
}

void scene_object_find_light_for_name(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObject>();
    auto const name_handle = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    auto const entity = state->native_get_int_field(self, &native.entity);
    std::string name;
    state->native_get_utf8_string(name_handle, &name);
    std::int32_t index = -1;
    with_instance(state, entity, [&](SceneObjectInstance& instance) { index = instance.find_light(name.c_str()); });
    state->native_push_int(index);
    state->native_method = nullptr;
}

void scene_object_element_get_name(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    auto const& native = method->native_object<SceneObjectElement>();
    engine::nlvm::ProtectedReference result;
    auto const self = state->native_get_this_reference();
    auto const element = read_element(state, native, self.handle);
    std::string name;
    auto* const instance = scene_object_instance_for_entity(state, element.entity);
    if (instance != nullptr) {
        auto found = false;
        {
            SimulationLock const lock;
            found = instance->scene_object_element_name(element.element, &name);
        }
        if (found) {
            result = state->native_create_string_from_utf8(name);
        }
    }
    state->native_return_reference(result);
}

void scene_object_light_get_name(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    auto const& native = method->native_object<SceneObjectLight>();
    engine::nlvm::ProtectedReference result;
    auto const self = state->native_get_this_reference();
    auto const light = read_light(state, native, self.handle);
    std::string name;
    auto* const instance = scene_object_instance_for_entity(state, light.entity);
    if (instance != nullptr) {
        auto found = false;
        {
            SimulationLock const lock;
            found = instance->scene_object_light_name(light.element, &name);
        }
        if (found) {
            result = state->native_create_string_from_utf8(name);
        }
    }
    state->native_return_reference(result);
}

void scene_object_intern_set_entity_video_stream(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObject>();
    auto const stream_handle = state->native_pop_reference();
    auto const stream_index = static_cast<std::uint32_t>(state->native_pop_int());
    auto const entity = state->native_get_int_field(state->native_pop_reference(), &native.entity);
    if (stream_index <= MAXIMUM_VIDEO_STREAM_INDEX) {
        std::uint32_t texture = stream_handle;
        if (stream_handle != 0) {
            auto const stream = state->native_acquire_native_object(&streamed_video_native_type(), stream_handle);
            texture = stream.get() != nullptr ? static_cast<std::uint32_t>(static_cast<engine::VideoStream*>(stream.get())->registry_id) : 0;
        }
        with_instance(state, entity, [&](SceneObjectInstance& instance) { instance.set_entity_video_stream(stream_index, texture); });
    }
    state->native_method = nullptr;
}

void scene_object_element_get_absolute_translation(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    auto const& native = method->native_object<SceneObjectElement>();
    auto const self = state->native_get_this_reference();
    auto const element = read_element(state, native, self.handle);
    auto const vector = native.vector3f_fields.create_constructed(state);
    auto* const target = state->checked_object_words(vector.handle) + native.vector3f_fields.x.word;
    auto* const instance = scene_object_instance_for_entity(state, element.entity);
    engine::Matrix4x4<float> matrix;
    auto found = false;
    if (instance != nullptr) {
        SimulationLock const lock;
        found = instance->element_absolute_matrix(element.element, &matrix);
    }
    if (found) {
        engine::nlvm::store_value(target, engine::Vector3<float>{.x = matrix.columns[3].x, .y = matrix.columns[3].y, .z = matrix.columns[3].z});
    } else {
        engine::nlvm::store_value(target, engine::Vector3<float>{.x = 0, .y = 0, .z = 0});
    }
    state->native_return_reference(vector);
}
}
