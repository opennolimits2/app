#pragma once

#include "engine/vector.hpp"

namespace nolimits {

inline constexpr engine::Vector3<float> UP_AXIS = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
inline constexpr engine::Vector3<float> DOWN_AXIS = {.x = 0.0f, .y = -1.0f, .z = 0.0f};
inline constexpr engine::Vector3<float> RIGHT_AXIS = {.x = 1.0f, .y = 0.0f, .z = 0.0f};
inline constexpr engine::Vector3<float> LEFT_AXIS = {.x = -1.0f, .y = 0.0f, .z = 0.0f};
inline constexpr engine::Vector3<float> FORWARD_AXIS = {.x = 0.0f, .y = 0.0f, .z = 1.0f};
inline constexpr engine::Vector3<float> BACKWARD_AXIS = {.x = 0.0f, .y = 0.0f, .z = -1.0f};

}
