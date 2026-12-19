#pragma once

#include "engine/vector.hpp"

namespace nolimits {

inline float overbounce(float distance) {
    constexpr auto OVERBOUNCE_FACTOR = 1.001f;
    auto const divided = distance / OVERBOUNCE_FACTOR;
    auto const multiplied = distance * OVERBOUNCE_FACTOR;
    return !(distance < 0.0f) ? divided : multiplied;
}

inline engine::Vector3<float> clipped(engine::Vector3<float> const& vector, engine::Vector3<float> const& normal, float amount) {
    auto const scaled_x = normal.x * amount;
    auto const scaled_y = normal.y * amount;
    auto const scaled_z = normal.z * amount;
    return {.x = vector.x - scaled_x, .y = vector.y - scaled_y, .z = vector.z - scaled_z};
}

inline float blended(float comfort, float comfortable, float uncomfortable) {
    return (1.0f - comfort) * uncomfortable + comfort * comfortable;
}

}
