#pragma once

#include <cstdint>

namespace nolimits {

inline constexpr auto MAXIMUM_CHANNEL = 255.0f;

inline std::uint8_t byte_from_fraction(float value) {
    if (!(value > 0.0f)) {
        return 0;
    }
    if (!(value < 1.0f)) {
        return 0xff;
    }
    auto const scaled = value * MAXIMUM_CHANNEL;
    auto const rounding = !(scaled >= 0.0f) ? -0.49999988f : 0.5f;
    return static_cast<std::uint8_t>(static_cast<std::int32_t>(scaled + rounding));
}

}
