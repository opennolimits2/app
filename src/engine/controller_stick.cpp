#include "engine/controller_stick.hpp"

#include "engine/sound_layer_impl.hpp"

#include <cmath>

namespace engine {
void ControllerStick::update_polar() {
    length = std::sqrt(x * x + y * y);
    angle = std::atan2(x, y);
}

bool ControllerStick::is_active() const {
    return x != 0.0f || y != 0.0f;
}

bool ControllerStick::differs(ControllerStick const& other) const {
    return x != other.x || y != other.y;
}
}
