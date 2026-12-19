#pragma once

#include "engine/vector.hpp"

namespace engine {

void rgb_to_hsv(Vector3<float>& color);

void hsv_to_rgb(Vector3<float>& color);

}
