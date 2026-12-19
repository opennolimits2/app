#include "engine/color_gradient.hpp"

#include "engine/curve_key_insertion.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace engine {
namespace {
Vector3<float> offset_color(Vector3<float> const& color, float offset) {
    return {.x = color.x + offset, .y = color.y + offset, .z = offset + color.z};
}

Vector3<float> blended_color(Vector3<float> const& first, Vector3<float> const& second, float fraction) {
    auto const remaining = 1.0f - fraction;
    auto const first_z = remaining * first.z;
    auto const second_z = second.z * fraction;
    Vector3<float> const weighted_first = {.x = first.x * remaining, .y = first.y * remaining, .z = first_z};
    Vector3<float> const weighted_second = {.x = second.x * fraction, .y = second.y * fraction, .z = second_z};
    return {.x = weighted_first.x + weighted_second.x, .y = weighted_first.y + weighted_second.y, .z = first_z + second_z};
}
}

void ColorGradient::add_key(Vector3<float> const& color, float position) {
    set_curve_key(keys, position, ColorGradientKey{.position = position, .value = color});
}

Vector3<float> ColorGradient::evaluate(float position) const {
    auto const* const first = keys.data();
    auto const* const last = first + keys.size();
    if (std::isnan(position) || first == last) {
        return default_color;
    }
    if (first->position >= position) {
        auto const offset = (position - first->position) * slope_before;
        return offset_color(first->value, offset);
    }
    auto const& final_key = last[-1];
    if (final_key.position <= position) {
        auto const offset = (position - final_key.position) * slope_after;
        return offset_color(final_key.value, offset);
    }
    auto const* const key = std::ranges::lower_bound(first, last, position, {}, &ColorGradientKey::position);
    if (key->position == position) {
        return key->value;
    }
    if (key == first) {
        return first->value;
    }
    auto const& previous = key[-1];
    auto const fraction = (position - previous.position) / (key->position - previous.position);
    return blended_color(previous.value, key->value, fraction);
}
}
