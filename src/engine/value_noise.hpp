#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

inline constexpr std::size_t VALUE_NOISE_TABLE_SIZE = 512;

inline std::array<std::int32_t, VALUE_NOISE_TABLE_SIZE> value_noise_permutation{};
inline std::array<float, VALUE_NOISE_TABLE_SIZE> value_noise_values{};

float value_noise(float x, float y);

float value_noise_lattice(std::int32_t x, std::int32_t y, std::int32_t z);

float value_noise_3d(float x, float y, float z);

}
