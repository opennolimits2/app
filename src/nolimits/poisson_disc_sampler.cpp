#include "nolimits/poisson_disc_sampler.hpp"

#include "engine/pseudo_number_generator.hpp"
#include "engine/scalar_math.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

namespace {

constexpr float SQUARE_ROOT_OF_TWO = 1.41421354f;
constexpr std::int32_t NEIGHBOURHOOD_REACH = 2;
constexpr std::int32_t NEIGHBOURHOOD_END_OFFSET = 3;
constexpr std::int32_t PLACEMENT_ATTEMPTS = 30;

}

void PoissonDiscSampler::add_first_sample(std::vector<engine::Vector2<float>>& samples) {
    float x = 0;
    float y = 0;
    while (true) {
        x = static_cast<float>(static_cast<double>(size.x) * engine::random_fraction() + static_cast<double>(minimum.x));
        y = static_cast<float>(static_cast<double>(size.y) * engine::random_fraction() + static_cast<double>(minimum.y));
        if (maximum_center_distance_squared == nullptr) {
            break;
        }
        auto const offset_x = x - center.x;
        auto const squared_x = offset_x * offset_x;
        auto const offset_y = y - center.y;
        auto const squared_y = offset_y * offset_y;
        auto const distance_squared = squared_x + squared_y;
        if (!(distance_squared > *maximum_center_distance_squared)) {
            break;
        }
    }
    auto const cell = static_cast<double>(cell_size);
    auto const column = static_cast<std::int32_t>(static_cast<double>(x - minimum.x) / cell);
    auto const row = static_cast<std::int32_t>(static_cast<double>(y - minimum.y) / cell);
    grid[static_cast<std::size_t>(grid_width * row + column)].position = {.x = x, .y = y};
    grid[static_cast<std::size_t>(grid_width * row + column)].occupied = true;
    active.push_back({.x = x, .y = y});
    samples.push_back({.x = x, .y = y});
}

bool PoissonDiscSampler::add_sample_near(engine::Vector2<float> const& point, std::vector<engine::Vector2<float>>& samples) {
    auto const radius = static_cast<double>(minimum_distance);
    auto const distance = radius * engine::random_fraction() + radius;
    auto const angle = engine::random_fraction() * engine::radians(360.0);
    auto const sine = std::sin(angle);
    auto const cosine = std::cos(angle);
    auto const offset_x = distance * sine;
    auto const x = static_cast<float>(offset_x + static_cast<double>(point.x));
    if (!(x >= minimum.x) || !(x < maximum.x)) {
        return false;
    }
    auto const offset_y = distance * cosine;
    auto const y = static_cast<float>(offset_y + static_cast<double>(point.y));
    if (!(y > minimum.y) || !(y < maximum.y)) {
        return false;
    }
    if (maximum_center_distance_squared != nullptr) {
        auto const center_x = x - center.x;
        auto const squared_x = center_x * center_x;
        auto const center_y = y - center.y;
        auto const squared_y = center_y * center_y;
        auto const distance_squared = squared_x + squared_y;
        if (!(distance_squared <= *maximum_center_distance_squared)) {
            return false;
        }
    }
    auto const cell = static_cast<double>(cell_size);
    auto const column = static_cast<std::int32_t>(static_cast<double>(x - minimum.x) / cell);
    auto const row = static_cast<std::int32_t>(static_cast<double>(y - minimum.y) / cell);
    auto const first_column = std::max(column, NEIGHBOURHOOD_REACH) - NEIGHBOURHOOD_REACH;
    auto const end_column = std::min(column + NEIGHBOURHOOD_END_OFFSET, grid_width);
    auto const first_row = std::max(row, NEIGHBOURHOOD_REACH) - NEIGHBOURHOOD_REACH;
    auto const end_row = std::min(row + NEIGHBOURHOOD_END_OFFSET, grid_height);
    if (first_column < end_column && first_row < end_row) {
        for (auto neighbour_column = first_column; neighbour_column < end_column; ++neighbour_column) {
            for (auto neighbour_row = first_row; neighbour_row < end_row; ++neighbour_row) {
                auto const& neighbour = grid[static_cast<std::size_t>(neighbour_row) * static_cast<std::size_t>(grid_width) +
                                             static_cast<std::size_t>(neighbour_column)];
                if (!neighbour.occupied) {
                    continue;
                }
                auto const neighbour_x = x - neighbour.position.x;
                auto const squared_x = neighbour_x * neighbour_x;
                auto const neighbour_y = y - neighbour.position.y;
                auto const squared_y = neighbour_y * neighbour_y;
                auto const neighbour_distance = std::sqrt(squared_x + squared_y);
                if (neighbour_distance < minimum_distance) {
                    return false;
                }
            }
        }
    }
    active.push_back({.x = x, .y = y});
    samples.push_back({.x = x, .y = y});
    grid[static_cast<std::size_t>(grid_width * row + column)].position = {.x = x, .y = y};
    grid[static_cast<std::size_t>(grid_width * row + column)].occupied = true;
    return true;
}

void PoissonDiscSampler::generate(std::vector<engine::Vector2<float>>& samples) {
    samples.clear();
    auto const cell_count = static_cast<std::int64_t>(grid_height) * static_cast<std::int64_t>(grid_width);
    if (static_cast<std::int32_t>(cell_count) == 0) {
        return;
    }
    active.clear();
    grid.resize(static_cast<std::size_t>(cell_count));
    for (auto& cell : grid) {
        cell.occupied = false;
    }
    add_first_sample(samples);
    while (!active.empty()) {
        auto const count = active.size();
        auto const picked = static_cast<std::size_t>(engine::random_fraction() * static_cast<double>(count));
        auto const index = count > picked ? picked : 0;
        auto const point = active[index];
        auto found = false;
        if (attempts >= 1) {
            for (std::int32_t attempt = 0; attempt < attempts; ++attempt) {
                found = add_sample_near(point, samples) || found;
            }
        }
        if (!found) {
            active.erase(active.begin() + static_cast<std::ptrdiff_t>(index));
        }
    }
}

void PoissonDiscSampler::generate_around(engine::Vector2<float> const& origin, float extent, float radius, std::int32_t placement_attempts,
                                         std::vector<engine::Vector2<float>>& samples) {
    auto limit = extent * extent;
    minimum_distance = radius;
    cell_size = radius / SQUARE_ROOT_OF_TWO;
    minimum = {.x = origin.x - extent, .y = origin.y - extent};
    maximum = {.x = origin.x + extent, .y = origin.y + extent};
    size = {.x = maximum.x - minimum.x, .y = maximum.y - minimum.y};
    center = {.x = (minimum.x + maximum.x) * 0.5f, .y = (minimum.y + maximum.y) * 0.5f};
    maximum_center_distance_squared = &limit;
    attempts = placement_attempts;
    grid_width = static_cast<std::int32_t>(size.x / cell_size) + 1;
    grid_height = static_cast<std::int32_t>(size.y / cell_size) + 1;
    generate(samples);
    maximum_center_distance_squared = nullptr;
}

void generate_poisson_disc_samples(std::size_t count, std::vector<engine::Vector2<float>>& samples, float extent) {
    samples.clear();
    PoissonDiscSampler sampler;
    if (!(extent > 0.0f) || count == 0) {
        return;
    }
    if (count == 1) {
        samples.push_back({});
        return;
    }
    std::int32_t direction = 0;
    auto radius = extent * 0.5f;
    auto const minimum = 0.0f - extent;
    auto const maximum = extent + 0.0f;
    auto const limit = extent * extent;
    auto const size = maximum - minimum;
    auto const sum = minimum + maximum;
    auto const center = sum * 0.5f;
    auto factor = 2.0f;
    for (auto step = 0; step < 100; ++step) {
        auto limit_value = limit;
        sampler.minimum = {.x = minimum, .y = minimum};
        sampler.maximum = {.x = maximum, .y = maximum};
        sampler.size = {.x = size, .y = size};
        sampler.center = {.x = center, .y = center};
        auto const cell = radius / SQUARE_ROOT_OF_TWO;
        sampler.minimum_distance = radius;
        sampler.cell_size = cell;
        sampler.maximum_center_distance_squared = &limit_value;
        auto const cells = static_cast<std::int32_t>(size / cell) + 1;
        sampler.grid_width = cells;
        sampler.grid_height = cells;
        sampler.attempts = PLACEMENT_ATTEMPTS;
        sampler.generate(samples);
        sampler.maximum_center_distance_squared = nullptr;
        auto const produced = samples.size();
        if (produced == count) {
            break;
        }
        auto const halved = (factor + -1.0f) * 0.5f + 1.0f;
        auto const shrink = direction == 1 ? halved : factor;
        auto const shrunk_radius = radius / shrink;
        auto const grow = direction == -1 ? halved : factor;
        auto const grown_radius = radius * grow;
        if (produced <= count) {
            factor = shrink;
            direction = -1;
            radius = shrunk_radius;
        } else {
            factor = grow;
            direction = 1;
            radius = grown_radius;
        }
    }
}

}
