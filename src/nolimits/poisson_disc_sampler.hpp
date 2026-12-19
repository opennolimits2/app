#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct PoissonDiscCell {
    engine::Vector2<float> position;
    bool occupied = false;
};

struct PoissonDiscSampler {
    std::vector<PoissonDiscCell> grid;
    std::vector<engine::Vector2<float>> active;
    engine::Vector2<float> minimum;
    engine::Vector2<float> maximum;
    engine::Vector2<float> center;
    engine::Vector2<float> size;
    float const* maximum_center_distance_squared = nullptr;
    float minimum_distance = 0;
    float cell_size = 0;
    std::int32_t grid_width = 0;
    std::int32_t grid_height = 0;
    std::int32_t attempts = 0;

    void generate(std::vector<engine::Vector2<float>>& samples);
    void generate_around(engine::Vector2<float> const& origin, float extent, float radius, std::int32_t placement_attempts,
                         std::vector<engine::Vector2<float>>& samples);
    void add_first_sample(std::vector<engine::Vector2<float>>& samples);
    bool add_sample_near(engine::Vector2<float> const& point, std::vector<engine::Vector2<float>>& samples);
};

void generate_poisson_disc_samples(std::size_t count, std::vector<engine::Vector2<float>>& samples, float extent);
}
