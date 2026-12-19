#include "engine/float_curve.hpp"

#include <algorithm>
#include <cmath>
#include <span>

namespace engine {
float FloatCurve::evaluate(float position) const {
    auto const* const first = keys.data();
    auto const* const last = first + keys.size();
    if (std::isnan(position) || first == last) {
        return default_value;
    }
    if (first->position >= position) {
        return (position - first->position) * slope_before + first->value;
    }
    auto const& final_key = last[-1];
    if (final_key.position <= position) {
        return (position - final_key.position) * slope_after + final_key.value;
    }
    auto const* const key = std::ranges::lower_bound(first, last, position, {}, &FloatCurveKey::position);
    if (key->position == position) {
        return key->value;
    }
    if (key == first) {
        return first->value;
    }
    auto const& previous = key[-1];
    auto const fraction = (position - previous.position) / (key->position - previous.position);
    return previous.value * (1 - fraction) + key->value * fraction;
}

void FloatCurve::set_key(float position, float const& value) {
    auto const key = std::ranges::lower_bound(keys, position, {}, &FloatCurveKey::position);
    if (key == keys.end()) {
        keys.push_back({.position = position, .value = value});
        return;
    }
    if (key->position == position) {
        key->value = value;
        return;
    }
    keys.insert(key, {.position = position, .value = value});
}

void FloatCurve::set_keys(std::span<FloatCurveKey const> new_keys) {
    for (auto const& key : new_keys) {
        set_key(key.position, key.value);
    }
}
}
