#pragma once

#include <array>
#include <cstdint>

namespace engine {

struct TileablePerlinNoisePlane {
    float fraction_x = 0;
    float fraction_y = 0;
    float fade_x = 0;
    float fade_y = 0;
    std::int32_t lower_left_hash = 0;
    std::int32_t lower_right_hash = 0;
    std::int32_t upper_left_hash = 0;
    std::int32_t upper_right_hash = 0;

    void prepare(float x, float y, std::int32_t period_x, std::int32_t period_y);
    float noise(float z, std::int32_t period_z) const;
};

float integer_noise(std::int32_t seed);

void initialize_noise_tables();

float perlin_noise_3d(float x, float y, float z);

float perlin_noise(float x, float y);

float tileable_perlin_noise_3d(float x, float y, float z, std::int32_t period_x, std::int32_t period_y, std::int32_t period_z);

}
