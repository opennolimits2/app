#pragma once

#include "engine/vector.hpp"

namespace nolimits {

template <typename Component>
void clamp_to_park_bounds(engine::Vector3<Component>& position);

void clamp_to_view_bounds(engine::Vector3<float>& position);

void clamp_to_camera_bounds(engine::Vector3<float>& position);

}
