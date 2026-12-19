#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstdint>

namespace engine {
struct HsbColor {
    float hue = 0.0f;
    float saturation = 0.0f;
    float brightness = 0.0f;

    void apply_to(std::uint32_t& color) const;
};
}
