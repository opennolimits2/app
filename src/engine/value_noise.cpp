#include "engine/value_noise.hpp"

#include "engine/scalar_math.hpp"

#include <cmath>
#include <cstdint>

namespace engine {

namespace {

constexpr std::uint32_t TABLE_MASK = 0x1ff;

}

float value_noise(float x, float y) {
    auto const& permutation = value_noise_permutation;
    auto const& values = value_noise_values;
    auto const cell_x = static_cast<std::int32_t>(std::floor(x));
    auto const fraction_x = x - static_cast<float>(cell_x);
    auto const cell_y = static_cast<std::int32_t>(std::floor(y));
    auto const fraction_y = y - static_cast<float>(cell_y);
    auto const column = static_cast<std::uint32_t>(cell_x);
    auto const row = static_cast<std::uint32_t>(permutation[static_cast<std::uint32_t>(cell_y) & TABLE_MASK]);
    auto const next_row = static_cast<std::uint32_t>(permutation[(static_cast<std::uint32_t>(cell_y) + 1) & TABLE_MASK]);
    auto const bottom_left = values[permutation[(row + column) & TABLE_MASK]];
    auto const bottom_right = values[permutation[(row + (column + 1)) & TABLE_MASK]];
    auto const top_left = values[permutation[(next_row + column) & TABLE_MASK]];
    auto const top_right = values[permutation[(next_row + (column + 1)) & TABLE_MASK]];
    auto const bottom = interpolated(bottom_left, bottom_right, fraction_x);
    auto const top = interpolated(top_left, top_right, fraction_x);
    return interpolated(bottom, top, fraction_y);
}

float value_noise_lattice(std::int32_t x, std::int32_t y, std::int32_t z) {
    auto const& permutation = value_noise_permutation;
    auto const plane = static_cast<std::uint32_t>(permutation[static_cast<std::uint32_t>(z) & TABLE_MASK]);
    auto const row = static_cast<std::uint32_t>(permutation[(plane + static_cast<std::uint32_t>(y)) & TABLE_MASK]);
    return value_noise_values[permutation[(row + static_cast<std::uint32_t>(x)) & TABLE_MASK]];
}

float value_noise_3d(float x, float y, float z) {
    auto const& permutation = value_noise_permutation;
    auto const& values = value_noise_values;
    auto const cell_x = static_cast<std::int32_t>(std::floor(x));
    auto const fraction_x = x - static_cast<float>(cell_x);
    auto const cell_y = static_cast<std::int32_t>(std::floor(y));
    auto const fraction_y = y - static_cast<float>(cell_y);
    auto const cell_z = static_cast<std::int32_t>(std::floor(z));
    auto const fraction_z = z - static_cast<float>(cell_z);
    auto const column = static_cast<std::uint32_t>(cell_x);
    auto const next_column = column + 1;
    auto const row = static_cast<std::uint32_t>(cell_y);
    auto const next_row = row + 1;
    auto const plane = static_cast<std::uint32_t>(permutation[static_cast<std::uint32_t>(cell_z) & TABLE_MASK]);
    auto const next_plane = static_cast<std::uint32_t>(permutation[(static_cast<std::uint32_t>(cell_z) + 1) & TABLE_MASK]);
    auto const value = [&](std::uint32_t plane_hash, std::uint32_t row_offset, std::uint32_t column_offset) {
        auto const row_hash = static_cast<std::uint32_t>(permutation[(plane_hash + row_offset) & TABLE_MASK]);
        return values[permutation[(row_hash + column_offset) & TABLE_MASK]];
    };
    auto const near_lower = interpolated(value(plane, row, column), value(plane, row, next_column), fraction_x);
    auto const near_upper = interpolated(value(plane, next_row, column), value(plane, next_row, next_column), fraction_x);
    auto const near = interpolated(near_lower, near_upper, fraction_y);
    auto const far_lower = interpolated(value(next_plane, row, column), value(next_plane, row, next_column), fraction_x);
    auto const far_upper = interpolated(value(next_plane, next_row, column), value(next_plane, next_row, next_column), fraction_x);
    auto const far = interpolated(far_lower, far_upper, fraction_y);
    return interpolated(near, far, fraction_z);
}

}
