#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace nolimits {
struct DoubleCurveKey {
    float position = 0;
    double value = 0;
};

struct DoubleCurve {
    std::vector<DoubleCurveKey> keys;
    double default_value = 0;
    float slope_before = 0;
    float slope_after = 0;

    void set_key(float position, double const& value);

    double evaluate(float position) const {
        auto const* const first = keys.data();
        auto const* const last = first + keys.size();
        if (std::isnan(position) || first == last) {
            return default_value;
        }
        if (first->position >= position) {
            return first->value + static_cast<double>((position - first->position) * slope_before);
        }
        auto const& final_key = last[-1];
        if (final_key.position <= position) {
            return final_key.value + static_cast<double>((position - final_key.position) * slope_after);
        }
        auto const* const key = std::ranges::lower_bound(first, last, position, {}, &DoubleCurveKey::position);
        if (key->position == position) {
            return key->value;
        }
        if (key == first) {
            return first->value;
        }
        auto const& previous = key[-1];
        auto const fraction = (position - previous.position) / (key->position - previous.position);
        auto const remaining = static_cast<double>(1.0f - fraction);
        return previous.value * remaining + key->value * static_cast<double>(fraction);
    }
};
}
