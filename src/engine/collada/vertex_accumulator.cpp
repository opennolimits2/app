#include "engine/collada/vertex_accumulator.hpp"

#include "engine/runtime_exception.hpp"

#include <cmath>
#include <cstdint>
#include <limits>

namespace engine::collada {
std::int32_t VertexAccumulator::index_or_add(Vertex const& vertex) {
    auto const found = indices.lower_bound(vertex);
    if (found != indices.end() && !(vertex < found->first)) {
        return found->second;
    }
    if (indices.size() >= INT32_MAX) {
        throw_runtime_exception("Too many vertices");
    }
    auto const value = static_cast<std::int32_t>(indices.size());
    indices.emplace(vertex, value);
    return value;
}

std::int64_t VertexAccumulator::add_vertex(Vertex const& vertex, std::uint32_t position_index) {
    auto const index = static_cast<std::int64_t>(index_or_add(vertex));
    if (vertices.size() == static_cast<std::uint64_t>(index)) {
        vertices.push_back(vertex);
        position_indices.push_back(position_index);
    }
    return index;
}
}
