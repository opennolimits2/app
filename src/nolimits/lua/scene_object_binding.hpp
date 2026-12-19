#pragma once

#include <sol/sol.hpp>

namespace nolimits {

struct SceneObjectInstance;

}

namespace nolimits::lua {

struct SceneObject {
    SceneObjectInstance* instance = nullptr;
};

void bind_scene_object(sol::table types);

}
