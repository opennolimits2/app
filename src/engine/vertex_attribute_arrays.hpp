#pragma once

#include "engine/shader_flag.hpp"
#include "engine/vertex_format.hpp"

#include <cstdint>
#include <vector>

namespace engine {
struct VertexAttributeArrays {
    ShaderFlag flags{};
    std::uint8_t next_array = 0;
    std::int8_t position = -1;
    std::int8_t normal = -1;
    std::int8_t color = -1;
    std::int8_t first_tex_coord = -1;
    std::int8_t second_tex_coord = -1;
    std::int8_t third_tex_coord = -1;
    std::int8_t fourth_tex_coord = -1;
    std::int8_t additional_coord = -1;
    std::int8_t tangent = -1;
    std::int8_t bitangent = -1;
    std::int8_t skinning_weights = -1;
    std::int8_t autosprite_major_axis = -1;
    std::int8_t autosprite_minor_axis = -1;
    std::int8_t autosprite_tangent_factors = -1;
    std::int8_t autosprite_extra = -1;
    PositionEncoding position_encoding = PositionEncoding::none;
    bool deformed = false;
    bool blended_when_sorted = false;

    void allocate(std::int8_t& array);
};
}
