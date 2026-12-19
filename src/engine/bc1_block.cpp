#include "engine/bc1_block.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
void Bc1Block::diffuse_color_error(ColorErrors& errors, std::size_t index, Vector3<float> const& difference) {
    auto const not_last_column = (index & 3) != 3;
    if (not_last_column) {
        add_scaled(errors[index + 1], difference, 7.0f / 16.0f);
    }
    if (index >= 12) {
        return;
    }
    if ((index & 3) != 0) {
        add_scaled(errors[index + 3], difference, 3.0f / 16.0f);
    }
    add_scaled(errors[index + 4], difference, 5.0f / 16.0f);
    if (not_last_column) {
        add_scaled(errors[index + 5], difference, 1.0f / 16.0f);
    }
}

float Bc1Block::add_square(float sum, float value, std::size_t point) {
    if (point < 12) {
        auto const square = value * value;
        return sum + square;
    }
    return value * value + sum;
}

Vector3<float> Bc1Block::decode_565(std::uint16_t value) {
    return {
        .x = static_cast<float>((value >> 11) & 31) * (1.0f / 31.0f),
        .y = static_cast<float>((value >> 5) & 63) * (1.0f / 63.0f),
        .z = static_cast<float>(value & 31) * (1.0f / 31.0f),
    };
}
}
