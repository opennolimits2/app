#pragma once

#include "engine/shader_flag.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

struct MeshBase;
struct VertexBufferWriter;
struct VertexConversionScratch;
template <typename Real>
struct Matrix4x3rm;

enum class VertexArrayFormat : std::uint8_t {
    none = 0,
    one_float = 1,
    two_floats = 2,
    three_floats = 3,
    four_floats = 4,
    four_normalized_bytes = 5,
};

struct VertexFormat {
    std::array<VertexArrayFormat, 0x20> array_formats{};
    std::uint8_t position_array = 0xff;
    std::uint8_t normal_array = 0xff;
    std::uint8_t skinning_weights_array = 0xff;

    bool equals(VertexFormat const& other) const;
    std::uint64_t vertex_size() const;
    std::uint32_t array_offset(std::uint32_t array) const;
};

enum class Semantic : std::uint8_t {
    zero = 1,
    position,
    position_with_back_side,
    color,
    normal,
    first_texture_coordinate,
    second_texture_coordinate,
    tangent,
    bitangent,
    quad_center,
    quad_center_with_minor_length,
    quad_major_axis,
    quad_minor_axis,
    quad_tangent_factors,
    conversion_position,
    conversion_plane,
    skinning,
    first_texture_attribute,
};

enum class VertexElementComponents : std::uint8_t {
    x = 0,
    y = 1,
    z = 2,
    w = 3,
    xyz = 4,
    all = 5,
};

struct VertexElement {
    std::uint8_t semantic : 6 = 0;
    bool broadcast : 1 = false;
    bool reserved_bit : 1 = false;
    VertexElementComponents components : 3 = VertexElementComponents::x;
    std::uint8_t array : 5 = 0;
};

enum class PositionEncoding : std::uint8_t {
    none,
    back_side,
    autosprite,
    autosprite2,
    autosprite3,
};

}
