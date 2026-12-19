#include "engine/render_object_buffer_node.hpp"

#include "engine/game_object.hpp"
#include "engine/index_buffer.hpp"
#include "engine/program_environment.hpp"
#include "engine/vertex_buffer.hpp"

#include <cstdint>
#include <memory>

namespace engine {
void RenderObjectBufferNode::release_buffers() {
    if (vertex_buffer != nullptr) {
        vertex_buffer->release_range(first_vertex, vertex_count);
        vertex_buffer.reset();
        first_vertex = 0;
        vertex_count = 0;
    }
    if (index_buffer != nullptr) {
        index_buffer->release_range(first_index, index_count);
        index_buffer.reset();
        first_index = 0;
        index_count = 0;
    }
}

RenderObjectBufferNode::RenderObjectBufferNode(std::shared_ptr<VertexBuffer> const& vertex_buffer, std::int32_t first_vertex,
                                               std::int32_t vertex_count, std::shared_ptr<IndexBuffer> const& index_buffer,
                                               std::int32_t first_index, std::int32_t index_count)
    : vertex_buffer(vertex_buffer),
      first_vertex(first_vertex),
      vertex_count(vertex_count),
      index_buffer(index_buffer),
      first_index(first_index),
      index_count(index_count) {}

void RenderObjectBufferNode::assign_buffers(std::shared_ptr<VertexBuffer> const& new_vertex_buffer, std::int32_t new_first_vertex,
                                            std::int32_t new_vertex_count, std::shared_ptr<IndexBuffer> const& new_index_buffer,
                                            std::int32_t new_first_index, std::int32_t new_index_count) {
    vertex_buffer = new_vertex_buffer;
    first_vertex = new_first_vertex;
    vertex_count = new_vertex_count;
    index_buffer = new_index_buffer;
    first_index = new_first_index;
    index_count = new_index_count;
}
}
