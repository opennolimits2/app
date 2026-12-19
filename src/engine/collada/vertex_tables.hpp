#pragma once

#include "engine/collada/animation_conversion.hpp"
#include "engine/collada/document.hpp"
#include "engine/file_path.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/model.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <vector>

namespace engine::collada {
struct VertexTables {
    std::vector<Vertex> vertices;
    std::vector<Vector3<float>> positions;
    std::vector<Vector3<float>> normals;
    std::vector<Vector2<float>> texture_coordinates_first;
    std::vector<Vector2<float>> texture_coordinates_second;
    std::vector<std::uint32_t> colors;

    void decode_vertex_inputs(std::unique_ptr<Input> const* begin, std::unique_ptr<Input> const* end, Mesh const* mesh);
};
}
