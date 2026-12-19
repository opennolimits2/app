#include "engine/color_space.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace engine {

namespace {

constexpr auto DEGREES_PER_SECTOR = 60.0f;
constexpr auto FULL_CIRCLE_DEGREES = 360.0f;

float clamped_channel(float value, float maximum) {
    auto const clamped = value < maximum ? value : maximum;
    return value > 0 ? clamped : 0.0f;
}

}

void rgb_to_hsv(Vector3<float>& color) {
    auto const red = color.x;
    auto const green = color.y;
    auto const blue = color.z;
    auto const lower = green < red ? green : red;
    auto const minimum = blue < lower ? blue : lower;
    auto const upper = red < green ? green : red;
    auto const maximum = upper < blue ? blue : upper;
    auto const delta = maximum - minimum;
    auto hue = 0.0f;
    if (delta != 0) {
        if (red == maximum) {
            hue = (green - blue) / delta;
        } else if (green == maximum) {
            hue = (blue - red) / delta + 2.0f;
        } else if (blue == maximum) {
            hue = (red - green) / delta + 4.0f;
        }
    }
    auto const degrees = hue * DEGREES_PER_SECTOR;
    auto const below_full_circle = !(degrees >= FULL_CIRCLE_DEGREES) ? degrees : degrees + -FULL_CIRCLE_DEGREES;
    auto const wrapped = !(degrees < 0) ? below_full_circle : degrees + FULL_CIRCLE_DEGREES;
    auto const saturation_ratio = delta / maximum;
    auto const saturation = maximum != 0 ? saturation_ratio : 0.0f;
    color = {.x = wrapped, .y = saturation, .z = maximum};
}

void hsv_to_rgb(Vector3<float>& color) {
    auto hue = color.x;
    auto const saturation_input = color.y;
    auto const value_input = color.z;
    if (hue < 0 || hue >= FULL_CIRCLE_DEGREES) {
        hue = std::fmod(hue, FULL_CIRCLE_DEGREES);
        if (hue < 0) {
            hue = hue + FULL_CIRCLE_DEGREES;
        }
    }
    auto const saturation = saturation_input > 0 ? std::fmin(saturation_input, 1.0f) : 0.0f;
    auto const sector_position = hue / DEGREES_PER_SECTOR;
    auto const sector = static_cast<std::int32_t>(sector_position);
    if (static_cast<std::uint32_t>(sector) > 5) {
        return;
    }
    auto const value = std::fmax(value_input, 0.0f);
    auto const fraction = sector_position - static_cast<float>(static_cast<std::int32_t>(sector_position));
    auto const unsaturated = value * (1 - saturation);
    auto const floor_channel = std::max(unsaturated, 0.0f);
    auto const falling = [&] { return clamped_channel(value * (1 - fraction * saturation), value); };
    auto const rising = [&] {
        auto const remaining = 1 - fraction;
        return clamped_channel(value * (1 - remaining * saturation), value);
    };
    switch (sector) {
    case 0:
        color = {.x = value, .y = rising(), .z = floor_channel};
        return;
    case 1:
        color = {.x = falling(), .y = value, .z = floor_channel};
        return;
    case 2:
        color = {.x = floor_channel, .y = value, .z = rising()};
        return;
    case 3:
        color = {.x = floor_channel, .y = falling(), .z = value};
        return;
    case 4:
        color = {.x = rising(), .y = floor_channel, .z = value};
        return;
    default:
        color = {.x = value, .y = floor_channel, .z = falling()};
        return;
    }
}

}
