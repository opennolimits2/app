#pragma once

#include "engine/collada/animation_conversion.hpp"
#include "engine/collada/document.hpp"
#include "engine/file_path.hpp"
#include "engine/model.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vertex.hpp"

#include <cstdint>
#include <map>
#include <vector>

namespace engine::collada {
struct VertexAccumulator {
    std::map<Vertex, std::int32_t> indices;
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> position_indices;

    std::int32_t index_or_add(Vertex const& vertex);
    std::int64_t add_vertex(Vertex const& vertex, std::uint32_t position_index);
};
}
