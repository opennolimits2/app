#pragma once

#include "engine/game_object.hpp"
#include "engine/matrix.hpp"
#include "engine/render_object.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <forward_list>
#include <memory>

namespace engine {
struct IndexBuffer;
struct VertexBuffer;

struct RenderObjectBufferNode {
    RenderObjectBufferNodeOwner next;
    std::shared_ptr<VertexBuffer> vertex_buffer;
    std::int32_t first_vertex = 0;
    std::int32_t vertex_count = 0;
    std::shared_ptr<IndexBuffer> index_buffer;
    std::int32_t first_index = 0;
    std::int32_t index_count = 0;

    RenderObjectBufferNode() = default;
    RenderObjectBufferNode(std::shared_ptr<VertexBuffer> const& vertex_buffer, std::int32_t first_vertex, std::int32_t vertex_count,
                           std::shared_ptr<IndexBuffer> const& index_buffer, std::int32_t first_index, std::int32_t index_count);
    void assign_buffers(std::shared_ptr<VertexBuffer> const& new_vertex_buffer, std::int32_t new_first_vertex, std::int32_t new_vertex_count,
                        std::shared_ptr<IndexBuffer> const& new_index_buffer, std::int32_t new_first_index, std::int32_t new_index_count);
    void release_buffers();
};
}
