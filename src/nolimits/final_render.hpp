#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
struct RefObject;
}

namespace nolimits {
struct CapSetup;
struct CreationMeshBuilder;
struct Track;
struct RailSweepOutput;

struct ProfileVertex {
    engine::Vector2<float> position;
    engine::Vector2<float> normal;
    float texture_coordinate = 0;
};

struct ProfileEdge {
    std::int32_t first_vertex = 0;
    std::int32_t second_vertex = 0;
};

using ProfileTriangle = std::array<std::int32_t, 3>;

void standard_tube_dimensions(float diameter, double& standard_diameter, double& wall_thickness);

void align_level_of_detail_counts(std::int32_t* first_count, std::int32_t* second_count, std::int32_t* third_count, std::int32_t* fourth_count,
                                  std::int32_t* first_steps, std::int32_t* second_steps, std::int32_t* third_steps, std::int32_t* fourth_steps,
                                  double length, double spacing);

}
