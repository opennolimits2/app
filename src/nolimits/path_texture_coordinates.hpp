#pragma once

#include "engine/vertex.hpp"

#include <array>

namespace nolimits {

inline constexpr float FLAT_CAP_NORMAL_SCALE = 0.15f;

inline void lower_texture_coordinates(engine::Vertex& vertex, std::array<float, 2> const& scale) {
    vertex.position.y = vertex.position.y - 0.15f;
    float const scaled_normal_x = vertex.normal.x * FLAT_CAP_NORMAL_SCALE;
    float const scaled_normal_z = vertex.normal.z * FLAT_CAP_NORMAL_SCALE;
    float const shifted_x = vertex.position.x + scaled_normal_x;
    float const shifted_z = vertex.position.z + scaled_normal_z;
    float const negated_z = -shifted_z;
    vertex.texture_coordinates[0] = {.x = scale[0] * shifted_x, .y = scale[1] * negated_z};
}

inline void set_flat_texture_coordinates(engine::Vertex& vertex, std::array<float, 2> const& scale) {
    float const negated_z = -vertex.position.z;
    vertex.texture_coordinates[0] = {.x = scale[0] * vertex.position.x, .y = scale[1] * negated_z};
}

}
