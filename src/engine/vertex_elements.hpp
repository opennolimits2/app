#pragma once

#include "engine/shader_flag.hpp"
#include "engine/vertex_format.hpp"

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

struct VertexElements {
    std::uint8_t element_count = 0;
    std::array<VertexElement, 64> elements{};

    void add_element(std::uint8_t semantic, bool broadcast, std::uint32_t array, VertexElementComponents components);
    bool equals(VertexElements const& other) const;
    void write_vertex_attributes(MeshBase* mesh, VertexConversionScratch* scratch, VertexBufferWriter const* writer, std::int32_t source_index,
                                 std::int32_t destination_index, Matrix4x3rm<float> const* position_transform, Matrix4x3rm<float> const* normal_transform,
                                 std::vector<std::int32_t> const* bone_table, std::size_t bone_limit) const;

private:
    template <typename Components>
    static void keep_unreplaced_components(Components& current, Components const& previous, VertexElementComponents components);
};
}
