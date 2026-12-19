#include "engine/dbo_format.hpp"

#include "engine/dbo_conversion.hpp"
#include "engine/lightwave/lightwave_object_loader.hpp"
#include "engine/material.hpp"
#include "engine/scalar_math.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vertex.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>

namespace engine {
namespace {
constexpr auto PACKED_SCALE = 65025.0f;

constexpr auto BYTE_SCALE = 255.0f;

struct DboVertexRecord {
    Vector3<float> position;
    Vector3<float> normal;
    std::uint32_t color;
    std::array<Vector2<float>, 3> texture_coordinates;
};
}

void dboformat::Mesh::convert_triangles(StandardMesh* standard_mesh, Material* material) const {
    standard_mesh->resize_node_entries(static_cast<std::int32_t>(draw_primitive_count), false);
    if (draw_primitive_count == 0) {
        return;
    }
    std::uint32_t position = 0;
    for (std::uint64_t triangle = 0; triangle < draw_primitive_count; ++triangle, position += 3) {
        auto const* const indices = index_data.data();
        StandardFace entry;
        for (std::uint32_t corner = 0; corner != 3; ++corner) {
            auto const index = indices[position + corner];
            if (vertex_count <= index) {
                throw std::runtime_error("invalid index");
            }
            entry.vertices[corner] = index;
        }
        entry.material = IntrusivePointer<RefObject>::retained(material);
        standard_mesh->set_node_entry(static_cast<std::int32_t>(triangle), entry);
    }
}

void dboformat::Mesh::convert_vertices(StandardMesh* standard_mesh, DboModelOptions const* options) const {
    standard_mesh->resize_vertices(static_cast<std::int32_t>(vertex_count), false);
    if (vertex_count == 0) {
        return;
    }
    auto const* const data = vertex_data.data();
    auto const stride = fvf_size;
    auto const alpha_from_vector_length = [](float first, float second, float third) -> std::uint32_t {
        auto const squared = first * first + second * second + third * third;
        auto const clamped_square = squared > 0.0f ? std::fmin(squared, 1.0f) : 0.0f;
        auto const length = std::sqrt(clamped_square);
        if (!(length > 0.0f)) {
            return 0;
        }
        if (!(length < 1.0f)) {
            return 0xff;
        }
        return static_cast<std::uint32_t>(round_to_integer(length * BYTE_SCALE));
    };
    std::uint32_t offset = 0;
    for (std::uint64_t index = 0; index < vertex_count; ++index, offset += stride) {
        DboVertexRecord record;
        std::memcpy(&record, data + offset, sizeof(record));
        auto const& [first, second, third] = record.texture_coordinates;
        Vertex vertex;
        vertex.position = record.position;
        vertex.normal = record.normal;
        vertex.texture_coordinates[0] = {.x = first.x, .y = 1.0f - first.y};
        vertex.texture_coordinates[1] = {.x = 0, .y = 0};
        auto const source_color = record.color;
        auto const alpha = options->alpha_from_vector_length ?alpha_from_vector_length(second.x, second.y, third.x) : source_color >> 24;
        vertex.color = (source_color & 0xff) << 16 | alpha << 24 | (source_color & 0xff00) | (source_color >> 16 & 0xff);
        standard_mesh->set_vertex(static_cast<std::int32_t>(index), vertex);
        if (options->pack_vertex_attribute) {
            auto const encoded = third.y;
            auto const high = std::floor(encoded / PACKED_SCALE);
            auto const middle = std::floor(encoded / BYTE_SCALE - high * BYTE_SCALE);
            auto const low = encoded - high * PACKED_SCALE - middle * BYTE_SCALE;
            std::array<std::uint8_t, 4> const attribute = {static_cast<std::uint8_t>(clamped(round_to_integer(high), 0, 255)),
                                                           static_cast<std::uint8_t>(clamped(round_to_integer(middle), 0, 255)),
                                                           static_cast<std::uint8_t>(clamped(round_to_integer(low), 0, 255)), 0xff};
            standard_mesh->set_vertex_attribute(MeshAttributeType::packed_color, 0, static_cast<std::int32_t>(index), attribute.data());
        }
    }
}
}
