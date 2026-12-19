#include "engine/render_list_node.hpp"

#include "engine/allege.hpp"
#include "engine/index_buffer.hpp"
#include "engine/shader.hpp"
#include "engine/vertex_buffer.hpp"
#include "engine/vertex_input_layout.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>

namespace engine {
RenderListNode::RenderListNode(std::shared_ptr<VertexBuffer> const& vertex_buffer, Shader* shader) {
    assign_layout(vertex_buffer, shader);
}

RenderListNode::~RenderListNode() {
    entry.reset();
    ASSERT(next == nullptr);
}

void RenderListNode::assign_layout(std::shared_ptr<VertexBuffer> const& vertex_buffer, Shader* shader) {
    entry.reset();
    enabled_stages = shader->setup.enabled_stages;
    entry = shader->find_or_create_vertex_input_layout(vertex_buffer, 0);
}

void RenderListNode::set_triangle_range(IndexBuffer* buffer, std::int32_t first_index, std::int32_t count) {
    if (count < 1) {
        return;
    }
    triangle_indices = {.buffer = buffer,
                        .count = static_cast<std::uint32_t>(count),
                        .first = static_cast<std::uint32_t>(first_index)};
}
}
