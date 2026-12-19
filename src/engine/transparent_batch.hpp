#pragma once

#include "engine/dynamic_draw.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
struct Shader;

struct TransparentBatchVertex {
    Vector3<float> position;
    std::uint32_t color = 0;
    Vector2<float> texture_coordinate;
};

struct TransparentBatch {
    std::uint32_t capacity = 0;
    std::uint32_t used_bytes = 0;
    Shader const* shader = nullptr;
    DynamicVertexFlag flags = {};
    std::uint32_t vertex_stride = 0;
    std::uint32_t item_count = 0;
    std::vector<std::byte> vertex_data;

    template <typename Vertex>
    Vertex* next_vertices() {
        return reinterpret_cast<Vertex*>(vertex_data.data() + used_bytes);
    }
};
}
