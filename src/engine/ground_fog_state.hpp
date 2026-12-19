#pragma once

#include "engine/vector.hpp"

#include <array>

namespace engine {

template <typename Real>
struct Plane;

void compute_ground_fog_state(Vector3<float> const* position, Plane<float> const* plane, float height, std::array<Vector4<float>, 3>* state);
void compute_water_depth_state(std::array<Vector4<float>, 3>* state);
void push_water_depth_state(std::array<Vector4<float>, 3> const* state);
void pop_water_depth_state();

}
