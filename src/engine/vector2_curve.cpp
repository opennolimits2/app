#include "engine/vector2_curve.hpp"

#include "engine/curve_key_insertion.hpp"
#include "engine/vector2_curve_key.hpp"

#include <algorithm>
#include <cmath>

namespace engine {
Vector2<float> Vector2Curve::evaluate(float position) const {
    auto const* const first = keys.data();
    auto const* const last = first + keys.size();
    if (std::isnan(position) || first == last) {
        return default_value;
    }
    if (first->position >= position) {
        auto const offset = (position - first->position) * slope_before;
        return first->offset_value(offset);
    }
    auto const& final_key = last[-1];
    if (final_key.position <= position) {
        auto const offset = (position - final_key.position) * slope_after;
        return final_key.offset_value(offset);
    }
    auto const* const key = std::ranges::lower_bound(first, last, position, {}, &Vector2CurveKey::position);
    if (key->position == position) {
        return key->value;
    }
    if (key == first) {
        return first->value;
    }
    auto const& previous = key[-1];
    auto const fraction = (position - previous.position) / (key->position - previous.position);
    auto const remaining = 1 - fraction;
    Vector2<float> const weighted_previous = {.x = previous.value.x * remaining, .y = previous.value.y * remaining};
    Vector2<float> const weighted_next = {.x = key->value.x * fraction, .y = key->value.y * fraction};
    return {.x = weighted_previous.x + weighted_next.x, .y = weighted_previous.y + weighted_next.y};
}

void Vector2Curve::set_key(float position, Vector2<float> const& value) {
    set_curve_key(keys, position, Vector2CurveKey{.position = position, .value = value});
}
}
