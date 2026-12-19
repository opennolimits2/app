#pragma once

#include "engine/collada/animation_conversion.hpp"
#include "engine/collada/document.hpp"
#include "engine/collada/vertex_tables.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/model.hpp"
#include "engine/ref_object.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <vector>

namespace engine::collada {
struct TriangleAccumulator;

struct IndexLayout {
    std::uint32_t vertex_offset;
    std::uint32_t position_offset;
    std::uint32_t normal_offset;
    std::uint32_t texture_coordinate_0_offset;
    std::uint32_t texture_coordinate_1_offset;
    std::uint32_t color_offset;
    std::uint32_t stride;

    IndexLayout(std::vector<std::unique_ptr<Input>> const* inputs);
    std::int32_t compose_vertex(Vertex& vertex, std::uint32_t const* indices, std::uint64_t indices_size, VertexTables const& tables) const;
    void convert_primitive_indices(std::uint32_t vertex_count, std::uint32_t const* indices, std::uint64_t index_limit, VertexTables const& tables,
                                   RefObject* material, TriangleAccumulator& accumulator) const;
};
}
