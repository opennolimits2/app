#include "nolimits/lua/scene_object_binding.hpp"

#include "nolimits/lua/engine_access.hpp"
#include "nolimits/lua/math3d_binding.hpp"
#include "nolimits/lua/scene_object_element_binding.hpp"
#include "nolimits/lua/scene_object_light_binding.hpp"
#include "nolimits/lua/simulation_mutex.hpp"
#include "nolimits/scene_object_instance_control.hpp"

#include "engine/moving_mesh_object.hpp"
#include "nolimits/scene_object_instance.hpp"

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace nolimits::lua {

namespace {

SceneObjectElement element_by_name(SceneObject const& scene_object, std::string const& name) {
    for (std::size_t index = 0; index < scene_object.instance->elements.size(); ++index) {
        auto const* const element = static_cast<engine::MovingMeshObject const*>(scene_object.instance->elements[index].get());
        if (element->mesh_node->name == name) {
            return {.instance = scene_object.instance, .index = static_cast<std::int32_t>(index)};
        }
    }
    throw sol::error("Element '" + name + "' not found");
}

SceneObjectLight light_by_name(SceneObject const& scene_object, std::string const& name) {
    std::lock_guard const lock(simulation_mutex());
    auto const index = scene_object.instance->light_for_name(name.c_str());
    if (index < 0) {
        throw sol::error("Light '" + name + "' not found");
    }
    return {.instance = scene_object.instance, .index = index};
}

Vector3f translation(SceneObject const& scene_object) {
    std::lock_guard const lock(simulation_mutex());
    auto const& instance = *scene_object.instance;
    return instance.scripted ? instance.script_translation : instance.translation;
}

Matrix4x4f matrix(SceneObject const& scene_object) {
    Vector3f rotation;
    Vector3f position;
    Vector3f scale;
    {
        std::lock_guard const lock(simulation_mutex());
        auto const& instance = *scene_object.instance;
        rotation = instance.scripted ? instance.script_rotation : instance.rotation;
        position = instance.scripted ? instance.script_translation : instance.translation;
        scale = instance.scripted ? instance.script_scale : instance.scale;
    }
    Matrix4x4f result{};
    compose_scene_object_matrix(rotation, position, scale, result);
    return result;
}

auto lights(SceneObject const& scene_object) {
    std::vector<SceneObjectLight> result;
    for (std::size_t index = 0; index < scene_object.instance->lights.size(); ++index) {
        result.push_back({.instance = scene_object.instance, .index = static_cast<std::int32_t>(index)});
    }
    return sol::as_table(std::move(result));
}

}

void bind_scene_object(sol::table types) {
    types.new_usertype<SceneObject>("scene_object", sol::no_constructor, "element_by_name", &element_by_name, "light_by_name", &light_by_name, "lights", sol::readonly_property(&lights),
                                    "translation", sol::readonly_property(&translation), "matrix", sol::readonly_property(&matrix));
}

}
