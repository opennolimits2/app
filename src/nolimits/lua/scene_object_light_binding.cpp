#include "nolimits/lua/scene_object_light_binding.hpp"

#include "nolimits/lua/simulation_mutex.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_instance_control.hpp"

#include <mutex>

namespace nolimits::lua {

namespace {

bool enabled(SceneObjectLight const& light) {
    std::lock_guard const lock(simulation_mutex());
    return light.instance->scene_object_light_enabled(light.index);
}

void set_enabled(SceneObjectLight const& light, bool value) {
    std::lock_guard const lock(simulation_mutex());
    light.instance->set_scene_object_light_enabled(light.index, value);
}

}

void bind_scene_object_light(sol::table types) {
    types.new_usertype<SceneObjectLight>("scene_object_light", sol::no_constructor, "enabled", sol::property(&enabled, &set_enabled));
}

}
