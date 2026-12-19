#pragma once

#include "engine/vector.hpp"

#include <vector>

namespace engine {
struct ColorGradientKey {
    float position = 0;
    Vector3<float> value;
};

struct ColorGradient {
    std::vector<ColorGradientKey> keys;
    Vector3<float> default_color;
    float slope_before = 0;
    float slope_after = 0;

    void add_key(Vector3<float> const& color, float position);
    Vector3<float> evaluate(float position) const;
};
}
