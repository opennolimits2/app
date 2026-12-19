#pragma once

#include "engine/matrix.hpp"
#include "engine/tangent_space.hpp"
#include "engine/vector.hpp"
#include "engine/vertex_format.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace engine {
struct VertexQuad {
    std::array<std::int32_t, 4> indices{};
    std::array<Vector3<float>, 4> positions{};
    std::array<Vector2<float>, 4> texture_coordinates{};
    Vector3<float> center{};
};

struct VertexQuadFrame {
    Vector3<float> major_axis;
    Vector3<float> minor_axis;
    float minor_length = 0;
    float major_offset = 0;

    void compute(std::int32_t source_index, VertexQuad const& quad);
};
}
