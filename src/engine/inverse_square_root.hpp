#pragma once

#include <bit>
#include <cmath>
#include <cstdint>

namespace engine {

inline float fast_inverse_square_root(float squared) {
    auto const half = squared * -0.5f;
    auto const estimate = std::bit_cast<float>(0x5f3759dfu - static_cast<std::uint32_t>(std::bit_cast<std::int32_t>(squared) >> 1));
    auto const scaled = half * estimate;
    auto const refined = scaled * estimate + 1.5f;
    return refined * estimate;
}

}
