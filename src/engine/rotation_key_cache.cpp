#include "engine/rotation_key_cache.hpp"

namespace engine {
void RotationKeyCache::set_squad_controls_to_rotation() {
    squad_from = rotation;
    squad_to = rotation;
    squad_from_control = rotation;
    squad_to_control = rotation;
}
}
