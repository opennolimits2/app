#include "engine/noise.hpp"

#include "engine/value_noise.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace engine {

namespace {

std::array<std::int32_t, 512> perlin_permutation{};
std::array<std::uint8_t, 512> perlin_gradient_indices{};
constexpr std::array<std::int32_t, 256> PERLIN_SOURCE_PERMUTATION = {
    151, 160, 137, 91, 90, 15, 131, 13, 201, 95, 96, 53, 194, 233, 7, 225,
    140, 36, 103, 30, 69, 142, 8, 99, 37, 240, 21, 10, 23, 190, 6, 148,
    247, 120, 234, 75, 0, 26, 197, 62, 94, 252, 219, 203, 117, 35, 11, 32,
    57, 177, 33, 88, 237, 149, 56, 87, 174, 20, 125, 136, 171, 168, 68, 175,
    74, 165, 71, 134, 139, 48, 27, 166, 77, 146, 158, 231, 83, 111, 229, 122,
    60, 211, 133, 230, 220, 105, 92, 41, 55, 46, 245, 40, 244, 102, 143, 54,
    65, 25, 63, 161, 1, 216, 80, 73, 209, 76, 132, 187, 208, 89, 18, 169,
    200, 196, 135, 130, 116, 188, 159, 86, 164, 100, 109, 198, 173, 186, 3, 64,
    52, 217, 226, 250, 124, 123, 5, 202, 38, 147, 118, 126, 255, 82, 85, 212,
    207, 206, 59, 227, 47, 16, 58, 17, 182, 189, 28, 42, 223, 183, 170, 213,
    119, 248, 152, 2, 44, 154, 163, 70, 221, 153, 101, 155, 167, 43, 172, 9,
    129, 22, 39, 253, 19, 98, 108, 110, 79, 113, 224, 232, 178, 185, 112, 104,
    218, 246, 97, 228, 251, 34, 242, 193, 238, 210, 144, 12, 191, 179, 162, 241,
    81, 51, 145, 235, 249, 14, 239, 107, 49, 192, 214, 31, 181, 199, 106, 157,
    184, 84, 204, 176, 115, 121, 50, 45, 127, 4, 150, 254, 138, 236, 205, 93,
    222, 114, 67, 29, 24, 72, 243, 141, 128, 195, 78, 66, 215, 61, 156, 180,
};

float perlin_gradient(std::int32_t hash, float x, float y) {
    switch (hash & 0xf) {
    case 0:
    case 12:
        return x + y;
    case 1:
    case 14:
        return y - x;
    case 2:
        return x - y;
    case 3:
        return -x - y;
    case 4:
    case 6:
        return x;
    case 5:
    case 7:
        return -x;
    case 8:
    case 10:
        return y;
    default:
        return -y;
    }
}

float perlin_fade(float t) {
    auto cube = t * (t * t);
    return cube * (t * (t * 6.0f + -15.0f) + 10.0f);
}

float perlin_lerp(float t, float from, float to) {
    auto remaining = 1.0f - t;
    return from * remaining + t * to;
}

float perlin_gradient_3d(std::int32_t hash, float x, float y, float z) {
    auto const low_bits = hash & 0xf;
    auto const first = low_bits < 8 ? x : y;
    auto const second = low_bits < 4 ? y : ((hash & 0xd) == 0xc ? x : z);
    auto const signed_first = (hash & 1) == 0 ? first : -first;
    auto const signed_second = (hash & 2) == 0 ? second : -second;
    return signed_first + signed_second;
}

float tileable_perlin_gradient(std::uint32_t gradient, float x, float y, float z) {
    switch (gradient) {
    case 1:
    case 14:
        return y - x;
    case 2:
        return x - y;
    case 3:
        return -x - y;
    case 4:
        return x + z;
    case 5:
        return z - x;
    case 6:
        return x - z;
    case 7:
        return -x - z;
    case 8:
        return y + z;
    case 9:
    case 13:
        return z - y;
    case 10:
        return y - z;
    case 11:
    case 15:
        return -y - z;
    default:
        return x + y;
    }
}

std::int32_t wrapped_cell(std::int32_t cell, std::int32_t period) {
    auto wrapped = period + (cell & 0xff);
    do {
        wrapped -= period;
    } while (wrapped >= period);
    return wrapped;
}

std::int32_t next_wrapped_cell(std::int32_t cell, std::int32_t period) {
    return cell + 1 == period ? 0 : cell + 1;
}

}

float integer_noise(std::int32_t seed) {
    auto value = static_cast<std::uint32_t>(seed);
    value = (value << 13) ^ value;
    auto hashed = (value * (value * value * 15731 + 789221) + 1376312589) & 0x7fffffff;
    return static_cast<float>(1.0 - static_cast<double>(static_cast<std::int32_t>(hashed)) / 1073741824.0);
}

float perlin_noise(float x, float y) {
    auto const& permutation = perlin_permutation;
    auto cell_x = static_cast<std::int32_t>(std::floor(x)) & 0xff;
    auto cell_y = static_cast<std::int32_t>(std::floor(y)) & 0xff;
    auto fraction_x = x - std::floor(x);
    auto fraction_y = y - std::floor(y);
    auto row = permutation[cell_x] + cell_y;
    auto next_row = permutation[cell_x + 1] + cell_y;
    auto corner = permutation[row];
    auto corner_above = permutation[row + 1];
    auto corner_right = permutation[next_row];
    auto corner_right_above = permutation[next_row + 1];
    auto bottom_left = perlin_gradient(permutation[corner], fraction_x, fraction_y);
    auto bottom_right = perlin_gradient(permutation[corner_right], fraction_x + -1.0f, fraction_y);
    auto top_left = perlin_gradient(permutation[corner_above], fraction_x, fraction_y + -1.0f);
    auto top_right = perlin_gradient(permutation[corner_right_above], fraction_x + -1.0f, fraction_y + -1.0f);
    auto fade_x = perlin_fade(fraction_x);
    auto bottom = perlin_lerp(fade_x, bottom_left, bottom_right);
    auto fade_y = perlin_fade(fraction_y);
    auto top = perlin_lerp(fade_x, top_left, top_right);
    return perlin_lerp(fade_y, bottom, top);
}

float perlin_noise_3d(float x, float y, float z) {
    auto const& permutation = perlin_permutation;
    auto const cell_x = static_cast<std::int32_t>(std::floor(x)) & 0xff;
    auto const cell_y = static_cast<std::int32_t>(std::floor(y)) & 0xff;
    auto const cell_z = static_cast<std::int32_t>(std::floor(z)) & 0xff;
    auto const fraction_x = x - std::floor(x);
    auto const fraction_y = y - std::floor(y);
    auto const fraction_z = z - std::floor(z);
    auto const fade_x = perlin_fade(fraction_x);
    auto const fade_y = perlin_fade(fraction_y);
    auto const fade_z = perlin_fade(fraction_z);
    auto const row = permutation[cell_x] + cell_y;
    auto const lower = permutation[row] + cell_z;
    auto const upper = permutation[row + 1] + cell_z;
    auto const next_row = permutation[cell_x + 1] + cell_y;
    auto const next_lower = permutation[next_row] + cell_z;
    auto const next_upper = permutation[next_row + 1] + cell_z;
    auto const previous_x = fraction_x + -1.0f;
    auto const previous_y = fraction_y + -1.0f;
    auto const previous_z = fraction_z + -1.0f;
    auto const near_lower = perlin_lerp(fade_x, perlin_gradient_3d(permutation[lower], fraction_x, fraction_y, fraction_z),
                                        perlin_gradient_3d(permutation[next_lower], previous_x, fraction_y, fraction_z));
    auto const near_upper = perlin_lerp(fade_x, perlin_gradient_3d(permutation[upper], fraction_x, previous_y, fraction_z),
                                        perlin_gradient_3d(permutation[next_upper], previous_x, previous_y, fraction_z));
    auto const near = perlin_lerp(fade_y, near_lower, near_upper);
    auto const far_lower = perlin_lerp(fade_x, perlin_gradient_3d(permutation[lower + 1], fraction_x, fraction_y, previous_z),
                                       perlin_gradient_3d(permutation[next_lower + 1], previous_x, fraction_y, previous_z));
    auto const far_upper = perlin_lerp(fade_x, perlin_gradient_3d(permutation[upper + 1], fraction_x, previous_y, previous_z),
                                       perlin_gradient_3d(permutation[next_upper + 1], previous_x, previous_y, previous_z));
    auto const far = perlin_lerp(fade_y, far_lower, far_upper);
    return perlin_lerp(fade_z, near, far);
}

float tileable_perlin_noise_3d(float x, float y, float z, std::int32_t period_x, std::int32_t period_y, std::int32_t period_z) {
    auto const& permutation = perlin_permutation;
    auto const cell_x = wrapped_cell(static_cast<std::int32_t>(std::floor(x)), period_x);
    auto const cell_y = wrapped_cell(static_cast<std::int32_t>(std::floor(y)), period_y);
    auto const cell_z = wrapped_cell(static_cast<std::int32_t>(std::floor(z)), period_z);
    auto const next_x = next_wrapped_cell(cell_x, period_x);
    auto const next_y = next_wrapped_cell(cell_y, period_y);
    auto const next_z = next_wrapped_cell(cell_z, period_z);
    auto const fraction_x = x - std::floor(x);
    auto const fraction_y = y - std::floor(y);
    auto const fraction_z = z - std::floor(z);
    auto const column = permutation[cell_x];
    auto const lower_left = permutation[column + cell_y];
    auto const upper_left = permutation[column + next_y];
    auto const next_column = permutation[next_x];
    auto const lower_right = permutation[next_column + cell_y];
    auto const upper_right = permutation[next_column + next_y];
    auto const gradient = [&](std::int32_t hash, std::int32_t cell) { return static_cast<std::uint32_t>(permutation[hash + cell]) & 0xf; };
    auto const previous_x = fraction_x + -1.0f;
    auto const previous_y = fraction_y + -1.0f;
    auto const previous_z = fraction_z + -1.0f;
    auto const near_lower_left = tileable_perlin_gradient(gradient(lower_left, cell_z), fraction_x, fraction_y, fraction_z);
    auto const near_lower_right = tileable_perlin_gradient(gradient(lower_right, cell_z), previous_x, fraction_y, fraction_z);
    auto const near_upper_left = tileable_perlin_gradient(gradient(upper_left, cell_z), fraction_x, previous_y, fraction_z);
    auto const near_upper_right = tileable_perlin_gradient(gradient(upper_right, cell_z), previous_x, previous_y, fraction_z);
    auto const far_lower_left = tileable_perlin_gradient(gradient(lower_left, next_z), fraction_x, fraction_y, previous_z);
    auto const far_lower_right = tileable_perlin_gradient(gradient(lower_right, next_z), previous_x, fraction_y, previous_z);
    auto const far_upper_left = tileable_perlin_gradient(gradient(upper_left, next_z), fraction_x, previous_y, previous_z);
    auto const far_upper_right = tileable_perlin_gradient(gradient(upper_right, next_z), previous_x, previous_y, previous_z);
    auto const fade_x = perlin_fade(fraction_x);
    auto const fade_y = perlin_fade(fraction_y);
    auto const fade_z = perlin_fade(fraction_z);
    auto const near_lower = perlin_lerp(fade_x, near_lower_left, near_lower_right);
    auto const near_upper = perlin_lerp(fade_x, near_upper_left, near_upper_right);
    auto const far_lower = perlin_lerp(fade_x, far_lower_left, far_lower_right);
    auto const far_upper = perlin_lerp(fade_x, far_upper_left, far_upper_right);
    auto const near = perlin_lerp(fade_y, near_lower, near_upper);
    auto const far = perlin_lerp(fade_y, far_lower, far_upper);
    return perlin_lerp(fade_z, near, far);
}

void TileablePerlinNoisePlane::prepare(float x, float y, std::int32_t period_x, std::int32_t period_y) {
    auto const& permutation = perlin_permutation;
    auto const cell_x = wrapped_cell(static_cast<std::int32_t>(std::floor(x)), period_x);
    auto const cell_y = wrapped_cell(static_cast<std::int32_t>(std::floor(y)), period_y);
    auto const next_x = next_wrapped_cell(cell_x, period_x);
    auto const next_y = next_wrapped_cell(cell_y, period_y);
    auto const cell_fraction_x = x - std::floor(x);
    auto const cell_fraction_y = y - std::floor(y);
    auto const column = permutation[cell_x];
    auto const next_column = permutation[next_x];
    *this = {
        .fraction_x = cell_fraction_x,
        .fraction_y = cell_fraction_y,
        .fade_x = perlin_fade(cell_fraction_x),
        .fade_y = perlin_fade(cell_fraction_y),
        .lower_left_hash = permutation[column + cell_y],
        .lower_right_hash = permutation[next_column + cell_y],
        .upper_left_hash = permutation[column + next_y],
        .upper_right_hash = permutation[next_column + next_y],
    };
}

float TileablePerlinNoisePlane::noise(float z, std::int32_t period_z) const {
    auto const& gradients = perlin_gradient_indices;
    auto const cell_z = wrapped_cell(static_cast<std::int32_t>(std::floor(z)), period_z);
    auto const next_z = next_wrapped_cell(cell_z, period_z);
    auto const fraction_z = z - std::floor(z);
    auto const previous_x = fraction_x + -1.0f;
    auto const previous_y = fraction_y + -1.0f;
    auto const previous_z = fraction_z + -1.0f;
    auto const gradient = [&](std::int32_t hash, std::int32_t cell) { return static_cast<std::uint32_t>(gradients[hash + cell]); };
    auto const near_lower_left = tileable_perlin_gradient(gradient(lower_left_hash, cell_z), fraction_x, fraction_y, fraction_z);
    auto const near_lower_right = tileable_perlin_gradient(gradient(lower_right_hash, cell_z), previous_x, fraction_y, fraction_z);
    auto const near_upper_left = tileable_perlin_gradient(gradient(upper_left_hash, cell_z), fraction_x, previous_y, fraction_z);
    auto const near_upper_right = tileable_perlin_gradient(gradient(upper_right_hash, cell_z), previous_x, previous_y, fraction_z);
    auto const far_lower_left = tileable_perlin_gradient(gradient(lower_left_hash, next_z), fraction_x, fraction_y, previous_z);
    auto const far_lower_right = tileable_perlin_gradient(gradient(lower_right_hash, next_z), previous_x, fraction_y, previous_z);
    auto const far_upper_left = tileable_perlin_gradient(gradient(upper_left_hash, next_z), fraction_x, previous_y, previous_z);
    auto const far_upper_right = tileable_perlin_gradient(gradient(upper_right_hash, next_z), previous_x, previous_y, previous_z);
    auto const near_lower = perlin_lerp(fade_x, near_lower_left, near_lower_right);
    auto const near_upper = perlin_lerp(fade_x, near_upper_left, near_upper_right);
    auto const far_lower = perlin_lerp(fade_x, far_lower_left, far_lower_right);
    auto const far_upper = perlin_lerp(fade_x, far_upper_left, far_upper_right);
    auto const near = perlin_lerp(fade_y, near_lower, near_upper);
    auto const far = perlin_lerp(fade_y, far_lower, far_upper);
    return perlin_lerp(perlin_fade(fraction_z), near, far);
}

void initialize_noise_tables() {
    auto& values = value_noise_values;
    auto& value_permutation = value_noise_permutation;
    for (std::size_t index = 0; index < VALUE_NOISE_TABLE_SIZE; ++index) {
        auto const seed = static_cast<std::int32_t>(index) * 2;
        values[index] = integer_noise(seed);
        auto const scaled = (static_cast<double>(integer_noise(seed + 1)) + 1.0) * 0.5 * 511.0;
        value_permutation[index] = static_cast<std::int32_t>(static_cast<std::int64_t>(scaled)) & 0x1ff;
    }
    auto& permutation = perlin_permutation;
    for (std::size_t index = 0; index < PERLIN_SOURCE_PERMUTATION.size(); ++index) {
        permutation[index] = PERLIN_SOURCE_PERMUTATION[index];
        permutation[index + PERLIN_SOURCE_PERMUTATION.size()] = PERLIN_SOURCE_PERMUTATION[index];
    }
    auto& gradients = perlin_gradient_indices;
    for (std::size_t index = 0; index < gradients.size(); ++index) {
        gradients[index] = static_cast<std::uint8_t>(permutation[index] & 0xf);
    }
}

}
