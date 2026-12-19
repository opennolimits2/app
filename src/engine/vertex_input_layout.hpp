#pragma once

#include "engine/render_queue.hpp"
#include "engine/shader.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct VertexBuffer;
struct EntityParameters;

struct VertexInputLayout {
    RenderQueue* first_static_queue = nullptr;
    RenderQueue** static_queue_tail = &first_static_queue;
    RenderQueue* first_moveable_queue = nullptr;
    RenderQueue** moveable_queue_tail = &first_moveable_queue;
    std::shared_ptr<Shader> shader;
    std::vector<std::unique_ptr<RenderQueue>> owned_queues;
    std::vector<RenderQueue*> free_static_queues;
    std::vector<RenderQueue*> free_moveable_queues;
    RenderQueue queue;
    VertexInputLayout* next_with_queues = nullptr;
    std::shared_ptr<VertexBuffer> vertex_buffer;
    std::int32_t base_vertex = 0;
    bool queued = false;

    VertexInputLayout(std::shared_ptr<Shader> source_shader, std::shared_ptr<VertexBuffer> source_vertex_buffer, std::int32_t first_vertex);
    VertexInputLayout(VertexInputLayout const&) = delete;
    VertexInputLayout& operator=(VertexInputLayout const&) = delete;
    ~VertexInputLayout();
    void recycle_queues();
    RenderQueue* acquire_render_queue(void* render_state, EntityParameters* parameters, std::uint32_t type);
    RenderQueue* acquire_moveable_render_queue(void* render_state, std::uint32_t type);
    RenderQueue* take_free_queue(std::vector<RenderQueue*>& free_queues);
    void queue_index_slice_for_state(void* render_state, IndexSlice const* slice, std::uint32_t type);
    void link_moveable_queue(RenderQueue* queue);
    void link_static_queue(RenderQueue* queue);
};

}
