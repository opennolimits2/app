#include "engine/vertex_input_layout.hpp"

#include "engine/allege.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/entity_parameters.hpp"
#include "engine/game_object.hpp"
#include "engine/material_shader.hpp"
#include "engine/render_queue.hpp"
#include "engine/render_submission.hpp"
#include "engine/renderer.hpp"
#include "engine/shader.hpp"
#include "engine/shader_execution.hpp"
#include "engine/vertex_buffer.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace engine {
namespace {
void remove_expired_layouts(Shader* shader) {
    auto& layouts = shader->vertex_input_layouts;
    for (auto index = layouts.size(); index != 0; --index) {
        auto& element = layouts[index - 1];
        if (!element.expired()) {
            continue;
        }
        if (index != layouts.size()) {
            element = std::move(layouts.back());
        }
        layouts.pop_back();
    }
}
}

VertexInputLayout::VertexInputLayout(std::shared_ptr<Shader> source_shader, std::shared_ptr<VertexBuffer> source_vertex_buffer,
                                     std::int32_t first_vertex)
    : shader(std::move(source_shader)), vertex_buffer(std::move(source_vertex_buffer)), base_vertex(first_vertex) {
    queue.initialize(this, nullptr, 0);
}

VertexInputLayout::~VertexInputLayout() {
    ASSERT(first_static_queue == nullptr);
    ASSERT(first_moveable_queue == nullptr);
    static_queue_tail = nullptr;
    moveable_queue_tail = nullptr;
    remove_expired_layouts(shader.get());
    queue.reset();
    free_moveable_queues.clear();
    free_static_queues.clear();
    owned_queues.clear();
}

namespace {
void register_layout_with_queues(VertexInputLayout* layout) {
    if (layout->queued) {
        return;
    }
    layout->queued = true;
    auto* const shader = layout->shader.get();
    layout->next_with_queues = shader->first_queued_layout;
    shader->first_queued_layout = layout;
}
}

RenderQueue* VertexInputLayout::take_free_queue(std::vector<RenderQueue*>& free_queues) {
    if (free_queues.empty()) {
        return owned_queues.emplace_back(std::make_unique<RenderQueue>()).get();
    }
    auto* const reused = free_queues.back();
    free_queues.pop_back();
    return reused;
}

void VertexInputLayout::link_moveable_queue(RenderQueue* queue) {
    queue->in_use = true;
    register_layout_with_queues(this);
    *moveable_queue_tail = queue;
    moveable_queue_tail = &queue->next_within_layout;
    auto* const shader = this->shader.get();
    *shader->moveable_queue_tail = queue;
    shader->moveable_queue_tail = &queue->next_within_state;
}

void VertexInputLayout::link_static_queue(RenderQueue* queue) {
    queue->in_use = true;
    register_layout_with_queues(this);
    *static_queue_tail = queue;
    static_queue_tail = &queue->next_within_layout;
    auto* const shader = this->shader.get();
    *shader->static_queue_tail = queue;
    shader->static_queue_tail = &queue->next_within_state;
}

RenderQueue* VertexInputLayout::acquire_render_queue(void* render_state, EntityParameters* parameters, std::uint32_t type) {
    if (render_state != nullptr) {
        auto* const queue = take_free_queue(free_moveable_queues);
        queue->initialize(this, parameters, static_cast<std::uint16_t>(type));
        queue->add_entity(static_cast<GameObject const*>(render_state));
        link_moveable_queue(queue);
        return queue;
    }
    auto* const queue = take_free_queue(free_static_queues);
    queue->initialize(this, parameters, static_cast<std::uint16_t>(type));
    link_static_queue(queue);
    return queue;
}

RenderQueue* VertexInputLayout::acquire_moveable_render_queue(void* render_state, std::uint32_t type) {
    auto* const queue = take_free_queue(free_moveable_queues);
    queue->initialize(this, nullptr, static_cast<std::uint16_t>(type));
    queue->add_entity(static_cast<GameObject const*>(render_state));
    link_moveable_queue(queue);
    return queue;
}

void VertexInputLayout::queue_index_slice_for_state(void* render_state, IndexSlice const* slice, std::uint32_t type) {
    for (auto* queue = first_moveable_queue; queue != nullptr; queue = queue->next_within_layout) {
        if (queue->source_slice != slice || queue->packed_fade != type) {
            continue;
        }
        queue->add_entity(static_cast<GameObject const*>(render_state));
        return;
    }
    auto* const queue = acquire_moveable_render_queue(render_state, type);
    queue->source_slice = slice;
    queue->add_index_slice(slice);
}

void VertexInputLayout::recycle_queues() {
    if (auto* current = first_static_queue; current != nullptr) {
        do {
            auto* const next = current->next_within_layout;
            current->next_within_state = nullptr;
            current->next_within_layout = nullptr;
            current->clear_queue_ranges();
            current->recycle_queue(free_static_queues);
            current = next;
        } while (current != nullptr);
        first_static_queue = nullptr;
        static_queue_tail = &first_static_queue;
    }
    if (auto* current = first_moveable_queue; current != nullptr) {
        do {
            auto* const next = current->next_within_layout;
            current->next_within_state = nullptr;
            current->next_within_layout = nullptr;
            current->clear_queue_ranges();
            current->source_slice = nullptr;
            current->recycle_queue(free_moveable_queues);
            current = next;
        } while (current != nullptr);
        first_moveable_queue = nullptr;
        moveable_queue_tail = &first_moveable_queue;
    }
    if (queue.in_use) {
        queue.next_within_state = nullptr;
        queue.clear_queue_ranges();
    }
    queued = false;
}
}
