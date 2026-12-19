#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {
struct HsbColor;

enum class LuminanceMode : std::int32_t {
    average,
    rec601_gamma,
    rec601_linear,
    rec709_linear,
};

enum class LuminanceWeights : std::int32_t {
    average,
    rec601,
    rec709,
};

struct PackedColor {
    std::uint32_t channels = 0;

    bool operator==(PackedColor const& other) const = default;

    std::uint8_t channel(std::size_t index) const {
        return static_cast<std::uint8_t>(channels >> (index * 8));
    }
    void set_channel(std::size_t index, std::uint8_t value) {
        auto const shift = index * 8;
        channels = (channels & ~(std::uint32_t{0xff} << shift)) | (std::uint32_t{value} << shift);
    }
    std::uint8_t red() const {
        return channel(0);
    }
    std::uint8_t green() const {
        return channel(1);
    }
    std::uint8_t blue() const {
        return channel(2);
    }
    std::uint8_t alpha() const {
        return channel(3);
    }
    void set_red_fraction(float fraction);
    void set_green_fraction(float fraction);
    void set_blue_fraction(float fraction);
    void set_alpha_fraction(float fraction);
    void set_alpha(std::uint8_t alpha);
    void set_red(std::uint8_t red);
    void set_green(std::uint8_t green);
    void set_blue(std::uint8_t blue);
    void set_opaque_color(std::uint32_t color);
    void blend_channels(std::uint32_t color, std::uint32_t red_weight, std::uint32_t green_weight, std::uint32_t blue_weight);
    std::uint32_t swapped_red_and_blue() const;
    void set_swapped_red_and_blue(std::uint32_t value);
    void set_from_rgb(Vector3<float> const& fractions);
    void set_from_linear_rgb(Vector3<float> const& fractions);
    void set_from_linear_rgba(Vector4<float> const& fractions);
    std::uint32_t luminance(LuminanceMode mode) const;
    float luminance_fraction(LuminanceMode mode) const;
    void set_interpolated(std::uint32_t from, std::uint32_t to, float factor, bool in_linear_space);
    void linear_fractions(Vector4<float>& fractions) const;
    void rgb_fractions(Vector3<float>& fractions) const;
    void linear_rgb_fractions(Vector3<float>& fractions) const;
    void hsb(HsbColor* hsb) const;
    void set_hsb(float hue, float saturation, float brightness);
    std::string hex_text(bool with_hash, bool with_alpha) const;
    std::string channels_text() const;
    static std::uint32_t from_hex_text(std::string const& text, bool allows_hash);

private:
    static std::uint32_t brightness_channel(float fraction);
};

std::uint32_t mix_linear_colors(std::int32_t count, float const* weights, PackedColor const* colors);

std::uint32_t normal_color(Vector3<float> const& normal, bool signed_bytes);

float color_luminance(std::array<float, 3> const& channels, LuminanceWeights weights);

float srgb_to_linear(float value);

float linear_to_srgb(float value);

void initialize_color_tables();

}
