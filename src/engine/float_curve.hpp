#pragma once

#include "engine/float_curve_key.hpp"

#include <span>
#include <vector>

namespace engine {

struct FloatCurve {
    std::vector<FloatCurveKey> keys;
    float default_value = 0;
    float slope_before = 0;
    float slope_after = 0;

    float evaluate(float position) const;
    void set_key(float position, float const& value);
    void set_keys(std::span<FloatCurveKey const> new_keys);
};

}
