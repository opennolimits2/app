#include "engine/color.hpp"

#include "engine/bitmap_conversion.hpp"
#include "engine/scalar_math.hpp"
#include "engine/string_tools.hpp"
#include "engine/text_format.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>

namespace engine {
namespace {
std::uint32_t channel_from_fraction(float fraction) {
    if (!(fraction > 0)) {
        return 0;
    }
    if (!(fraction < 1)) {
        return 0xff;
    }
    auto scaled = fraction * 255.0f;
    auto half = scaled >= 0 ? 0.5f : -0.49999988f;
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(scaled + half)) & 0xff;
}

}

void PackedColor::set_red_fraction(float fraction) {
    channels = (channels & 0xffffff00) | channel_from_fraction(fraction);
}

void PackedColor::set_green_fraction(float fraction) {
    channels = (channels & 0xffff00ff) | (channel_from_fraction(fraction) << 8);
}

void PackedColor::set_blue_fraction(float fraction) {
    channels = (channels & 0xff00ffff) | (channel_from_fraction(fraction) << 16);
}

void PackedColor::set_alpha_fraction(float fraction) {
    channels = (channels & 0x00ffffff) | (channel_from_fraction(fraction) << 24);
}

void PackedColor::set_from_rgb(Vector3<float> const& fractions) {
    channels = channel_from_fraction(fractions.x) | (channel_from_fraction(fractions.y) << 8) | (channel_from_fraction(fractions.z) << 16) | 0xff000000u;
}

void PackedColor::rgb_fractions(Vector3<float>& fractions) const {
    fractions.x = static_cast<float>(red()) / 255.0f;
    fractions.y = static_cast<float>(green()) / 255.0f;
    fractions.z = static_cast<float>(blue()) / 255.0f;
}

std::uint32_t mix_linear_colors(std::int32_t count, float const* weights, PackedColor const* colors) {
    Vector4<float> sum = {0.0f, 0.0f, 0.0f, 0.0f};
    if (count >= 1) {
        Vector4<float> accumulator = {0.0f, 0.0f, 0.0f, 0.0f};
        for (std::int32_t index = 0; index < count; ++index) {
            Vector4<float> fractions;
            colors[index].linear_fractions(fractions);
            auto const weight = weights[index];
            Vector4<float> const product = {weight * fractions.x, weight * fractions.y, weight * fractions.z, weight * fractions.w};
            accumulator = {product.x + accumulator.x, product.y + accumulator.y, product.z + accumulator.z, product.w + accumulator.w};
            sum = accumulator;
        }
    }
    PackedColor result;
    result.set_from_linear_rgba(sum);
    return result.channels;
}

std::uint32_t normal_color(Vector3<float> const& normal, bool signed_bytes) {
    constexpr float negative_bias = -0.49999988f;
    constexpr float HALF = 0.5f;
    std::array<std::int32_t, 3> channels;
    if (signed_bytes) {
        constexpr float SCALE = 127.0f;
        std::array<float, 3> const components = {normal.x, normal.y, normal.z};
        for (std::size_t index = 0; index < 3; ++index) {
            auto const scaled = components[index] * SCALE;
            auto const bias = scaled >= 0.0f ? HALF : negative_bias;
            auto const biased = scaled + bias;
            auto const truncated = truncated_to_int32(biased);
            channels[index] = std::max(std::min(truncated, 127), -127) + 128;
        }
    } else {
        constexpr float SCALE = 127.5f;
        std::array<float, 3> const components = {normal.x, normal.y, normal.z};
        for (std::size_t index = 0; index < 3; ++index) {
            auto const mapped = components[index] * SCALE + SCALE;
            auto const bias = mapped >= 0.0f ? HALF : negative_bias;
            auto const biased = mapped + bias;
            auto const truncated = truncated_to_int32(biased);
            channels[index] = std::max(std::min(truncated, 255), 0);
        }
    }
    return static_cast<std::uint32_t>(channels[0]) | ((static_cast<std::uint32_t>(channels[1]) & 0xff) << 8) |
           (static_cast<std::uint32_t>(channels[2]) << 16) | 0xff000000u;
}

float color_luminance(std::array<float, 3> const& channels, LuminanceWeights weights) {
    if (weights == LuminanceWeights::rec601) {
        auto const green_part = channels[1] * 0.587f;
        auto const red_and_green = channels[0] * 0.299f + green_part;
        return channels[2] * 0.114f + red_and_green;
    }
    if (weights == LuminanceWeights::rec709) {
        auto const green_part = channels[1] * 0.7152f;
        auto const red_and_green = channels[0] * 0.2126f + green_part;
        return channels[2] * 0.0722f + red_and_green;
    }
    return ((channels[0] + channels[1]) + channels[2]) / 3.0f;
}

void PackedColor::set_interpolated(std::uint32_t from, std::uint32_t to, float factor, bool in_linear_space) {
    constexpr float MAXIMUM_CHANNEL = 255.0f;
    auto const alpha_from = static_cast<float>(from >> 24) / MAXIMUM_CHANNEL;
    auto const alpha_to = static_cast<float>(to >> 24) / MAXIMUM_CHANNEL;
    auto const inverse = 1.0f - factor;
    auto const& table = BitmapConversion::srgb_to_linear_table();
    std::array<float, 3> from_channels;
    std::array<float, 3> to_channels;
    for (std::uint32_t index = 0; index < 3; ++index) {
        auto const shift = index * 8;
        auto const from_value = (from >> shift) & 0xff;
        auto const to_value = (to >> shift) & 0xff;
        from_channels[index] = in_linear_space ? table[from_value] : static_cast<float>(from_value) / MAXIMUM_CHANNEL;
        to_channels[index] = in_linear_space ? table[to_value] : static_cast<float>(to_value) / MAXIMUM_CHANNEL;
    }
    std::uint32_t result = 0;
    for (std::uint32_t index = 0; index < 3; ++index) {
        auto const kept = inverse * from_channels[index];
        auto const added = to_channels[index] * factor;
        auto const blended = kept + added;
        auto const value = in_linear_space ? BitmapConversion::linear_to_srgb_byte(blended) : channel_from_fraction(blended);
        result |= static_cast<std::uint32_t>(value) << (index * 8);
    }
    auto const kept_alpha = inverse * alpha_from;
    auto const added_alpha = alpha_to * factor;
    result |= channel_from_fraction(kept_alpha + added_alpha) << 24;
    channels = result;
}

std::string PackedColor::hex_text(bool with_hash, bool with_alpha) const {
    std::string text;
    if (with_hash) {
        text.push_back('#');
    }
    for (std::size_t index = 0; index < (with_alpha ? 4u : 3u); ++index) {
        auto const value = channel(index);
        text.push_back("0123456789abcdef"[value >> 4]);
        text.push_back("0123456789abcdef"[value & 0xf]);
    }
    return text;
}

std::string PackedColor::channels_text() const {
    std::string text;
    format_text(text, "{%d, %d, %d, %d}", red(), green(), blue(), alpha());
    return text;
}

std::uint32_t PackedColor::from_hex_text(std::string const& text, bool allows_hash) {
    auto digits = trimmed(text);
    if (allows_hash && !digits.empty() && digits[0] == '#') {
        digits.erase(0, 1);
    }
    digits.resize(std::min<std::size_t>(digits.size(), 8));
    auto const has_alpha = digits.size() > 6;
    unsigned int value = 0;
    if (std::sscanf(digits.c_str(), "%x", &value) != 1) {
        return 0xff000000;
    }
    if (has_alpha) {
        return (value << 24) | ((value & 0xff00) << 8) | ((value >> 8) & 0xff00) | (value >> 24);
    }
    return (value & 0xff00) | ((value >> 16) & 0xff) | (value << 16) | 0xff000000;
}

float srgb_to_linear(float value) {
    if (value <= 0.04045f) {
        return value / 12.92f;
    }
    return std::pow((value + 0.055f) / 1.055f, 2.4f);
}

float linear_to_srgb(float value) {
    if (value <= 0.0031308f) {
        return value * 12.92f;
    }
    return std::pow(value, 1.0f / 2.4f) * 1.055f + -0.055f;
}

void initialize_color_tables() {
    auto& linear = BitmapConversion::srgb_to_linear_table();
    for (std::int32_t index = 0; index < 256; ++index) {
        linear[static_cast<std::size_t>(index)] = srgb_to_linear(static_cast<float>(index) / 255.0f);
    }
    auto& srgb = BitmapConversion::linear_to_srgb_table();
    for (std::int32_t index = 0; index < static_cast<std::int32_t>(BitmapConversion::LINEAR_TO_SRGB_TABLE_SIZE); ++index) {
        auto const value = linear_to_srgb(static_cast<float>(index) / static_cast<float>(static_cast<std::int32_t>(BitmapConversion::LINEAR_TO_SRGB_TABLE_SIZE)));
        srgb[static_cast<std::size_t>(index)] = static_cast<std::uint8_t>(channel_from_fraction(value));
    }
}

}
