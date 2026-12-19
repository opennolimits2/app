#include "engine/color.hpp"

#include "engine/bitmap_conversion.hpp"
#include "engine/hsb_color.hpp"
#include "engine/scalar_math.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace engine {
std::uint32_t PackedColor::brightness_channel(float fraction) {
    constexpr auto negative_bias = -0x1.ffffffffffffcp-2;
    auto const scaled = static_cast<double>(fraction) * 255.0;
    auto const biased = scaled + (scaled >= 0.0 ? 0.5 : negative_bias);
    auto const narrowed = static_cast<std::int32_t>(truncated_to_int64(biased));
    return static_cast<std::uint32_t>(std::max(std::min(narrowed, 255), 0));
}

void PackedColor::set_alpha(std::uint8_t alpha) {
    channels = (channels & 0x00ffffff) | (static_cast<std::uint32_t>(alpha) << 24);
}

void PackedColor::set_red(std::uint8_t red) {
    channels = (channels & 0xffffff00) | red;
}

void PackedColor::set_green(std::uint8_t green) {
    channels = (channels & 0xffff00ff) | (static_cast<std::uint32_t>(green) << 8);
}

void PackedColor::set_blue(std::uint8_t blue) {
    channels = (channels & 0xff00ffff) | (static_cast<std::uint32_t>(blue) << 16);
}

void PackedColor::set_opaque_color(std::uint32_t color) {
    auto const alpha = static_cast<std::uint8_t>(channels >> 24);
    channels = color;
    set_alpha(alpha);
}

void PackedColor::blend_channels(std::uint32_t color, std::uint32_t red_weight, std::uint32_t green_weight, std::uint32_t blue_weight) {
    auto const current = channels;
    auto const red = ((color & 0xff) - (current & 0xff)) * red_weight;
    auto const green_current = current >> 8;
    auto const green = (((color >> 8) & 0xff) - (green_current & 0xff)) * green_weight;
    auto const blue_current = current >> 16;
    auto const blue = (((color >> 16) & 0xff) - (blue_current & 0xff)) * blue_weight;
    set_red(static_cast<std::uint8_t>((current + (red >> 8)) & 0xff));
    set_green(static_cast<std::uint8_t>((green_current + (green >> 8)) & 0xff));
    set_blue(static_cast<std::uint8_t>((blue_current + (blue >> 8)) & 0xff));
}

std::uint32_t PackedColor::swapped_red_and_blue() const {
    return (channels & 0xff00ff00) | ((channels & 0xff) << 16) | ((channels >> 16) & 0xff);
}

void PackedColor::set_swapped_red_and_blue(std::uint32_t value) {
    channels = (value & 0xff00ff00) | ((value & 0xff) << 16) | ((value >> 16) & 0xff);
}

void PackedColor::set_from_linear_rgb(Vector3<float> const& fractions) {
    auto const red = BitmapConversion::linear_to_srgb_byte(fractions.x);
    auto const green = BitmapConversion::linear_to_srgb_byte(fractions.y);
    auto const blue = BitmapConversion::linear_to_srgb_byte(fractions.z);
    channels = static_cast<std::uint32_t>(red) | (static_cast<std::uint32_t>(green) << 8) | (static_cast<std::uint32_t>(blue) << 16) | 0xff000000u;
}

void PackedColor::set_from_linear_rgba(Vector4<float> const& fractions) {
    auto const red = BitmapConversion::linear_to_srgb_byte(fractions.x);
    auto const green = BitmapConversion::linear_to_srgb_byte(fractions.y);
    auto const blue = BitmapConversion::linear_to_srgb_byte(fractions.z);
    constexpr float negative_bias = -0.49999988f;
    auto const limited = std::fmin(fractions.w, 1.0f);
    auto const scaled = limited * 255.0f;
    auto const selected = fractions.w > 0.0f ? scaled : 0.0f;
    auto const bias = selected < 0.0f ? negative_bias : 0.5f;
    auto const truncated = truncated_to_int32(selected + bias);
    auto const capped = truncated < 255 ? truncated : 255;
    auto const alpha = capped > 0 ? capped : 0;
    channels = static_cast<std::uint32_t>(red) | (static_cast<std::uint32_t>(green) << 8) | (static_cast<std::uint32_t>(blue) << 16) |
               (static_cast<std::uint32_t>(alpha) << 24);
}

void PackedColor::linear_fractions(Vector4<float>& fractions) const {
    auto const& table = BitmapConversion::srgb_to_linear_table();
    auto const channels = this->channels;
    fractions.x = table[channels & 0xff];
    fractions.y = table[(channels >> 8) & 0xff];
    auto const alpha = static_cast<float>((channels >> 24) & 0xff) / 255.0f;
    fractions.z = table[(channels >> 16) & 0xff];
    fractions.w = alpha;
}

std::uint32_t PackedColor::luminance(LuminanceMode mode) const {
    auto const red = channels & 0xff;
    auto const green = (channels >> 8) & 0xff;
    auto const blue = (channels >> 16) & 0xff;
    if (mode == LuminanceMode::rec601_gamma) {
        auto const value = color_luminance({static_cast<float>(red), static_cast<float>(green), static_cast<float>(blue)}, LuminanceWeights::rec601);
        auto const bias = value >= 0.0f ? 0.5f : -0.49999988f;
        auto const rounded = static_cast<std::int32_t>(value + bias);
        return static_cast<std::uint32_t>(std::max(std::min(rounded, 255), 0));
    }
    if (mode == LuminanceMode::rec601_linear || mode == LuminanceMode::rec709_linear) {
        auto const& table = BitmapConversion::srgb_to_linear_table();
        auto const value =
            color_luminance({table[red], table[green], table[blue]}, mode == LuminanceMode::rec601_linear ? LuminanceWeights::rec601 : LuminanceWeights::rec709);
        return BitmapConversion::linear_to_srgb_byte(value);
    }
    if (red == green && red == blue) {
        return red;
    }
    return (red + green + blue + 1) / 3;
}

float PackedColor::luminance_fraction(LuminanceMode mode) const {
    auto const red = channels & 0xff;
    auto const green = (channels >> 8) & 0xff;
    auto const blue = (channels >> 16) & 0xff;
    if (mode == LuminanceMode::rec601_gamma) {
        auto const value = color_luminance({static_cast<float>(red), static_cast<float>(green), static_cast<float>(blue)}, LuminanceWeights::rec601);
        return value / 255.0f;
    }
    if (mode == LuminanceMode::rec601_linear || mode == LuminanceMode::rec709_linear) {
        auto const& table = BitmapConversion::srgb_to_linear_table();
        return color_luminance({table[red], table[green], table[blue]}, mode == LuminanceMode::rec601_linear ? LuminanceWeights::rec601 : LuminanceWeights::rec709);
    }
    auto const red_and_green = static_cast<float>(red) + static_cast<float>(green);
    auto const sum = red_and_green + static_cast<float>(blue);
    return sum / 765.0f;
}

void PackedColor::linear_rgb_fractions(Vector3<float>& fractions) const {
    auto const& table = BitmapConversion::srgb_to_linear_table();
    auto const channels = this->channels;
    fractions.x = table[channels & 0xff];
    fractions.y = table[(channels >> 8) & 0xff];
    fractions.z = table[(channels >> 16) & 0xff];
}

void PackedColor::hsb(HsbColor* hsb) const {
    auto const channels = this->channels;
    std::uint32_t const red = channels & 0xff;
    std::uint32_t const green = (channels >> 8) & 0xff;
    std::uint32_t const blue_with_alpha = channels >> 16;
    std::uint32_t const blue = blue_with_alpha & 0xff;
    auto lowest = green < red ? green : red;
    lowest = lowest > blue ? blue_with_alpha : lowest;
    auto highest = red > green ? red : green;
    highest = highest < blue ? blue_with_alpha : highest;
    auto const value = highest & 0xff;
    auto const range = static_cast<double>(static_cast<std::int32_t>(value - (lowest & 0xff)));
    auto const value_double = static_cast<double>(value);
    float saturation = 0.0f;
    double sector_position = 0.0;
    if (value != 0) {
        saturation = static_cast<float>(range / value_double);
    }
    if (value != (lowest & 0xff)) {
        if (red == value) {
            sector_position = static_cast<double>(static_cast<std::int32_t>(green - blue)) / range;
        } else if (value == green) {
            sector_position = static_cast<double>(static_cast<std::int32_t>(blue - red)) / range + 2.0;
        } else if (value == blue) {
            sector_position = static_cast<double>(static_cast<std::int32_t>(red - green)) / range + 4.0;
        }
    }
    auto const degrees = sector_position * 60.0;
    auto const wrapped = degrees < 360.0 ? degrees : degrees + -360.0;
    auto const shifted = degrees + 360.0;
    hsb->hue = static_cast<float>(degrees >= 0.0 ? wrapped : shifted);
    hsb->saturation = saturation;
    hsb->brightness = static_cast<float>(value_double / 255.0);
}

void PackedColor::set_hsb(float hue, float saturation, float brightness) {
    if (std::fabs(hue) > 1.0e7f) {
        hue = std::fmod(hue, 360.0f);
        if (hue < 0.0f) {
            hue = hue + 360.0f;
        }
    } else {
        if (hue >= 360.0f) {
            do {
                hue += -360.0f;
            } while (hue >= 360.0f);
        }
        if (hue < 0.0f) {
            do {
                hue += 360.0f;
            } while (hue < 0.0f);
        }
    }
    auto const limited_saturation = saturation > 0.0f ? std::fmin(saturation, 1.0f) : 0.0f;
    auto const limited_brightness = brightness > 0.0f ? std::fmin(brightness, 1.0f) : 0.0f;
    auto const sector_position = hue / 60.0f;
    auto const sector = truncated_to_int32(sector_position);
    if (static_cast<std::uint32_t>(sector) > 5) {
        channels = 0xff000000;
        return;
    }
    auto const fraction = sector_position - static_cast<float>(truncated_to_int32(sector_position));
    auto const inverse_saturation = 1.0f - limited_saturation;
    auto const rising = 1.0f - fraction * limited_saturation;
    auto const falling_fraction = 1.0f - fraction;
    auto const falling = 1.0f - falling_fraction * limited_saturation;
    auto const falling_scaled = limited_brightness * falling;
    auto const rising_channel = brightness_channel(rising * limited_brightness);
    auto const lowest_channel = brightness_channel(inverse_saturation * limited_brightness);
    auto const falling_channel = brightness_channel(falling_scaled);
    auto const peak_channel = brightness_channel(limited_brightness);
    std::uint32_t red = 0;
    std::uint32_t green = 0;
    std::uint32_t blue = 0;
    switch (sector) {
    case 0:
        red = peak_channel;
        green = falling_channel;
        blue = lowest_channel;
        break;
    case 1:
        red = rising_channel;
        green = peak_channel;
        blue = lowest_channel;
        break;
    case 2:
        red = lowest_channel;
        green = peak_channel;
        blue = falling_channel;
        break;
    case 3:
        red = lowest_channel;
        green = rising_channel;
        blue = peak_channel;
        break;
    case 4:
        red = falling_channel;
        green = lowest_channel;
        blue = peak_channel;
        break;
    default:
        red = peak_channel;
        green = lowest_channel;
        blue = rising_channel;
        break;
    }
    channels = 0xff000000 | (blue << 16) | (green << 8) | red;
}
}
