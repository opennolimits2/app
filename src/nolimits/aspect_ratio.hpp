#pragma once

#include <cstdint>

namespace nolimits {

enum class AspectRatio {
    automatic = 0,
    four_by_three = 1,
    five_by_four = 2,
    sixteen_by_nine = 3,
    sixteen_by_ten = 4,
};

float aspect_ratio(AspectRatio ratio, std::int32_t width, std::int32_t height);

}
