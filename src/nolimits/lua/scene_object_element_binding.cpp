#include "nolimits/lua/scene_object_element_binding.hpp"

#include "nolimits/axis_angle.hpp"
#include "nolimits/lua/engine_access.hpp"
#include "nolimits/lua/math3d_binding.hpp"
#include "nolimits/lua/simulation_mutex.hpp"
#include "nolimits/scene_object_element_transform.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_instance_control.hpp"

#include <mutex>

namespace nolimits::lua {

namespace {

void set_rotation_euler(SceneObjectElement const& element, float x, float y, float z) {
    AxisAngle rotation;
    rotation.euler_rotation_to_axis_angle(x, y, z);
    std::lock_guard const lock(simulation_mutex());
    element.instance->set_scene_object_element_rotation(element.index, rotation);
}

void set_rotation_axis_angle(SceneObjectElement const& element, float angle, Vector3f const& axis) {
    AxisAngle const rotation{.axis = axis, .angle = angle};
    std::lock_guard const lock(simulation_mutex());
    element.instance->set_scene_object_element_rotation(element.index, rotation);
}

void set_translation(SceneObjectElement const& element, Vector3f const& translation) {
    std::lock_guard const lock(simulation_mutex());
    element.instance->set_scene_object_element_translation(element.index, translation);
}

void set_scale(SceneObjectElement const& element, Vector3f const& scale) {
    std::lock_guard const lock(simulation_mutex());
    element.instance->set_scene_object_element_scale(element.index, scale);
}

void set_autosprite_rotation_angle(SceneObjectElement const& element, float angle) {
    std::lock_guard const lock(simulation_mutex());
    element.instance->set_scene_object_element_autosprite_rotation_angle(element.index, angle);
}

void set_visible(SceneObjectElement const& element, bool visible) {
    std::lock_guard const lock(simulation_mutex());
    set_scene_object_element_visible(element.instance, element.index, visible);
}

void set_entity_color(SceneObjectElement const& element, Vector4f const& color) {
    std::lock_guard const lock(simulation_mutex());
    element.instance->set_scene_object_element_entity_color(element.index, 0, color);
}

Matrix4x4f absolute_matrix(SceneObjectElement const& element) {
    Matrix4x4f matrix{};
    std::lock_guard const lock(simulation_mutex());
    element.instance->element_absolute_matrix(element.index, &matrix);
    return matrix;
}

Matrix4x4f matrix(SceneObjectElement const& element) {
    Matrix4x4f result{};
    SceneObjectElementTransform transform;
    std::lock_guard const lock(simulation_mutex());
    if (element.instance->element_transform(element.index, &transform)) {
        transform.element_transform_to_matrix(&result);
    }
    return result;
}

void set_matrix(SceneObjectElement const& element, Matrix4x4f const& value) {
    SceneObjectElementTransform transform;
    transform.scene_object_element_transform_from_matrix(value);
    std::lock_guard const lock(simulation_mutex());
    element.instance->set_scene_object_element_transform(element.index, transform);
}

}

void bind_scene_object_element(sol::table types) {
    types.new_usertype<SceneObjectElement>(
        "scene_object_element", sol::no_constructor,
        "set_rotation", sol::overload(&set_rotation_euler, &set_rotation_axis_angle),
        "translation", sol::writeonly_property(&set_translation),
        "scale", sol::writeonly_property(&set_scale),
        "autosprite_rotation_angle", sol::writeonly_property(&set_autosprite_rotation_angle),
        "visible", sol::writeonly_property(&set_visible),
        "entity_color", sol::writeonly_property(&set_entity_color),
        "absolute_matrix", sol::readonly_property(&absolute_matrix),
        "matrix", sol::property(&matrix, &set_matrix));
}

}
