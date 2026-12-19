#include "engine/vertex_buffer_writer.hpp"

#include "engine/allege.hpp"
#include "engine/vertex_buffer.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace engine {
namespace {
constexpr std::size_t FLOAT_SIZE = sizeof(float);
}

VertexArrayFormat VertexBufferWriter::array_format(std::int32_t array) const {
    return format.array_formats[static_cast<std::size_t>(array)];
}

std::byte* VertexBufferWriter::element_address(std::int32_t array, std::int32_t vertex) const {
    return locked_vertices + array_offsets[static_cast<std::size_t>(array)] + static_cast<std::int64_t>(stride) * vertex;
}

void VertexBufferWriter::fill(std::byte* vertices, VertexFormat const* source_format, std::uint16_t source_stride, std::int32_t count,
                              std::uint16_t const* offsets) {
    locked_vertices = vertices;
    format = *source_format;
    stride = source_stride;
    locked_vertex_count = count;
    std::copy_n(offsets, array_count, array_offsets.begin());
}

void VertexBufferWriter::write_vector(std::int32_t array, std::int32_t vertex, float const* vector) const {
    auto const element_format = array_format(array);
    auto* const destination = element_address(array, vertex);
    if (element_format == VertexArrayFormat::four_normalized_bytes) {
        pack_normalized_bytes(4, vector, reinterpret_cast<std::uint8_t*>(destination));
        return;
    }
    ASSERT(element_format >= VertexArrayFormat::one_float && element_format <= VertexArrayFormat::four_floats);
    auto const component_count = static_cast<std::uint8_t>(element_format);
    std::memcpy(destination, vector, component_count * FLOAT_SIZE);
}

void VertexBufferWriter::write_bytes(std::int32_t array, std::int32_t vertex, std::uint8_t const* bytes) const {
    auto const element_format = array_format(array);
    auto* const destination = element_address(array, vertex);
    if (element_format == VertexArrayFormat::four_normalized_bytes) {
        std::memcpy(destination, bytes, 4);
        return;
    }
    ASSERT(element_format >= VertexArrayFormat::one_float && element_format <= VertexArrayFormat::four_floats);
    auto const component_count = static_cast<std::uint8_t>(element_format);
    std::array<float, 4> components;
    unpack_normalized_bytes(component_count, bytes, components.data());
    std::memcpy(destination, components.data(), component_count * FLOAT_SIZE);
}

void VertexBufferWriter::read_bytes(std::int32_t array, std::int32_t vertex, std::uint8_t* bytes) const {
    auto const element_format = array_format(array);
    auto const* const source = element_address(array, vertex);
    if (element_format == VertexArrayFormat::four_normalized_bytes) {
        std::memcpy(bytes, source, 4);
        return;
    }
    ASSERT(element_format >= VertexArrayFormat::one_float && element_format <= VertexArrayFormat::four_floats);
    auto const component_count = static_cast<std::uint8_t>(element_format);
    std::array<float, 4> components;
    std::memcpy(components.data(), source, component_count * FLOAT_SIZE);
    pack_normalized_bytes(component_count, components.data(), bytes);
    if (element_format == VertexArrayFormat::four_floats) {
        return;
    }
    std::fill(bytes + component_count, bytes + 3, std::uint8_t{0});
    bytes[3] = static_cast<std::uint8_t>(-1);
}

void VertexBufferWriter::read_vector(std::int32_t array, std::int32_t vertex, float* vector) const {
    auto const format = array_format(array);
    auto const* const source = element_address(array, vertex);
    if (format == VertexArrayFormat::four_normalized_bytes) {
        unpack_normalized_bytes(4, reinterpret_cast<std::uint8_t const*>(source), vector);
        return;
    }
    ASSERT(format >= VertexArrayFormat::one_float && format <= VertexArrayFormat::four_floats);
    auto const component_count = static_cast<std::uint8_t>(format);
    std::array<float, 4> components = {0.0f, 0.0f, 0.0f, 1.0f};
    std::memcpy(components.data(), source, component_count * FLOAT_SIZE);
    std::memcpy(vector, components.data(), sizeof(components));
}
}
