#include "nolimits/scene_object_instance_effect.hpp"

#include "nolimits/scene_object.hpp"

#include <cstdint>

namespace nolimits {
void SceneObjectInstanceEffect::set_enabled(bool value) {
    if (enabled == value) {
        return;
    }
    enabled = value;
}
}
