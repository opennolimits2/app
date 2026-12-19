#include "nolimits/aspect_ratio.hpp"

#include <cstdint>

namespace nolimits {

float aspect_ratio(AspectRatio ratio, std::int32_t width, std::int32_t height) {
    switch (ratio) {
    case AspectRatio::four_by_three:
        return 4.0f / 3.0f;
    case AspectRatio::five_by_four:
        return 1.25f;
    case AspectRatio::sixteen_by_nine:
        return 16.0f / 9.0f;
    case AspectRatio::sixteen_by_ten:
        return 1.6f;
    case AspectRatio::automatic:
        break;
    }
    if (width < 1 || height < 1) {
        return 1;
    }
    return static_cast<float>(width) / static_cast<float>(height);
}

}
