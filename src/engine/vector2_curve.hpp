#pragma once

#include "engine/vector.hpp"
#include "engine/vector2_curve_key.hpp"

#include <vector>

namespace engine {

struct Vector2Curve {
    std::vector<Vector2CurveKey> keys;
    Vector2<float> default_value;
    float slope_before = 0;
    float slope_after = 0;

    Vector2<float> evaluate(float position) const;
    void set_key(float position, Vector2<float> const& value);
};

}
