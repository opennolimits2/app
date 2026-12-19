#pragma once

namespace engine {

template <typename Real>
Real clamp_to_unit_interval(Real value) {
    if (!(value > 0)) {
        return 0;
    }
    if (value < 1) {
        return value;
    }
    return 1;
}

}
