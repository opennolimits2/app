#pragma once

#include "engine/vector.hpp"

namespace engine {
struct Vector2CurveKey {
    float position = 0;
    Vector2<float> value;

    Vector2<float> offset_value(float offset) const;
};
}
