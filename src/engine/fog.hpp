#pragma once

#include "engine/vector.hpp"

#include <cstdint>

namespace engine {

float scaled_fog_density(float density);
bool& fog_active();
Vector3<float>& active_fog_color();
float& active_fog_density();
Vector4<float>& distance_fog_parameters();
void set_fog(Vector4<float> const* color, float density);
void disable_fog();

}
