#include "nolimits/scene_object_light_source.hpp"

#include "engine/material.hpp"
#include "nolimits/scene_object.hpp"

namespace nolimits {
void SceneObjectLightSource::shrink_to_fit() {
    name.shrink_to_fit();
    parent.shrink_to_fit();
    cookie_texture_path.text.shrink_to_fit();
}
}
