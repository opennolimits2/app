#pragma once

#include "engine/gui/gui.hpp"
#include "engine/htmlbrowser/h_element.hpp"
#include "engine/htmlbrowser/h_visible_style.hpp"
#include "engine/intrusive_pointer.hpp"

#include <algorithm>
#include <cstdint>

namespace engine::htmlbrowser {

inline constexpr std::int32_t MAXIMUM_DIMENSION = 0x3e80;
inline constexpr char const* MESSAGE_FORMAT = "%s";

inline float rounding_bias(float value) {
    return !(value >= 0.0f) ? -0.49999988f : 0.5f;
}


}
