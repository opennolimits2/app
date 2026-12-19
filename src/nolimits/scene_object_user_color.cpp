#include "nolimits/scene_object_user_color.hpp"

#include "engine/material.hpp"
#include "nolimits/scene_object.hpp"

namespace nolimits {
void SceneObjectUserColor::shrink_to_fit() {
    label.shrink_to_fit();
    light_sources.shrink_to_fit();
}
}
