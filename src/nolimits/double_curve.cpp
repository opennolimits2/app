#include "nolimits/double_curve.hpp"

#include <algorithm>

namespace nolimits {

void DoubleCurve::set_key(float position, double const& value) {
    auto const key = std::ranges::lower_bound(keys, position, {}, &DoubleCurveKey::position);
    if (key == keys.end()) {
        DoubleCurveKey appended;
        appended.position = position;
        appended.value = value;
        keys.push_back(appended);
        return;
    }
    if (key->position == position) {
        key->value = value;
        return;
    }
    DoubleCurveKey inserted;
    inserted.position = position;
    inserted.value = value;
    keys.insert(key, inserted);
}

}
