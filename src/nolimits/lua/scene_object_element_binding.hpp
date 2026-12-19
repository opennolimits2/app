#pragma once

#include <sol/sol.hpp>

#include <cstdint>

namespace nolimits {

struct SceneObjectInstance;

}

namespace nolimits::lua {

struct SceneObjectElement {
    SceneObjectInstance* instance = nullptr;
    std::int32_t index = 0;
};

void bind_scene_object_element(sol::table types);

}
