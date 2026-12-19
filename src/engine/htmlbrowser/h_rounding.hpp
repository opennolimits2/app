#pragma once

#include "engine/gui/gui.hpp"

#include <cmath>
#include <cstdint>
#include <limits>

namespace engine::htmlbrowser {

inline std::int32_t ceiling_to_integer(float value) {
    if (std::isnan(value)) {
        return 0;
    }
    auto const ceiled = std::ceil(value);
    if (ceiled >= 2147483648.0f) {
        return std::numeric_limits<std::int32_t>::max();
    }
    if (ceiled <= -2147483648.0f) {
        return std::numeric_limits<std::int32_t>::min();
    }
    return static_cast<std::int32_t>(ceiled);
}

inline std::int32_t rounded_half_away_from_zero(float value) {
    auto const offset = !(value >= 0.0f) ? -0.49999988f : 0.5f;
    return static_cast<std::int32_t>(value + offset);
}

inline std::int32_t scaled(float factor) {
    return rounded_half_away_from_zero(gui::scale() * factor);
}
}
