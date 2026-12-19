#pragma once

#include "engine/tangent_space.hpp"
#include "engine/vertex_buffer.hpp"
#include "engine/vertex_format.hpp"

#include <cstdint>
#include <vector>

namespace engine {
struct VertexConversionScratch {
    TangentSpaceCache tangent_cache;
    std::vector<VertexConversionElement> elements;

    VertexConversionElement* find_element(MeshBase* mesh, std::int32_t source_index);
};
}
