#include "engine/hsb_color.hpp"

#include "engine/color.hpp"

#include <algorithm>
#include <cstdint>

namespace engine {
void HsbColor::apply_to(std::uint32_t& color) const {
    PackedColor edited = {.channels = color};
    edited.set_hsb(hue, saturation, brightness);
    color = edited.channels;
}
}
