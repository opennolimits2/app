#pragma once

#include "engine/flags.hpp"
#include "engine/matrix.hpp"
#include "engine/tangent_space.hpp"
#include "engine/vector.hpp"
#include "engine/vertex_format.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
struct VertexBufferWriter {
    static constexpr std::size_t array_count = 0x20;

    std::byte* locked_vertices = nullptr;
    VertexFormat format;
    std::int32_t locked_vertex_count = 0;
    std::uint16_t stride = 0;
    std::array<std::uint16_t, array_count> array_offsets;

    void fill(std::byte* vertices, VertexFormat const* source_format, std::uint16_t source_stride, std::int32_t count,
              std::uint16_t const* offsets);
    std::byte* element_address(std::int32_t array, std::int32_t vertex) const;
    void write_vector(std::int32_t array, std::int32_t vertex, float const* vector) const;
    void write_bytes(std::int32_t array, std::int32_t vertex, std::uint8_t const* bytes) const;
    void read_vector(std::int32_t array, std::int32_t vertex, float* vector) const;
    void read_bytes(std::int32_t array, std::int32_t vertex, std::uint8_t* bytes) const;
    VertexArrayFormat array_format(std::int32_t array) const;
};
}
