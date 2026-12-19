#include "engine/shader.hpp"

#include "engine/allege.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/material_shader.hpp"
#include "engine/pending_shaders.hpp"
#include "engine/render_queue.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/vertex_buffer.hpp"
#include "engine/vertex_input_layout.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace engine {
Shader::Shader(RendererShaderSetup const& source_setup) : setup(source_setup) {
    register_renderer_object();
}

Shader::~Shader() {
    static_queue_tail = nullptr;
    moveable_queue_tail = nullptr;
    unregister_renderer_object();
    auto& shaders = shader_cache();
    for (auto index = shaders.size(); index != 0;) {
        --index;
        if (!shaders[index].expired()) {
            continue;
        }
        if (index + 1 != shaders.size()) {
            shaders[index] = std::move(shaders.back());
        }
        shaders.pop_back();
    }
}

bool Shader::matches(RendererShaderSetup const& other_setup) const {
    return setup.equals(other_setup);
}

void Shader::append_static_queue(RenderQueue* queue) {
    *static_queue_tail = queue;
    static_queue_tail = &queue->next_within_state;
}

std::shared_ptr<Shader> create_shader(RendererShaderSetup const& setup) {
    auto& cache = shader_cache();
    for (auto const& entry : cache) {
        auto locked = entry.lock();
        if (locked == nullptr || !locked->matches(setup)) {
            continue;
        }
        return locked;
    }
    auto created = std::make_shared<Shader>(setup);
    cache.emplace_back(created);
    return created;
}

std::vector<std::weak_ptr<Shader>>& shader_cache() {
    static std::vector<std::weak_ptr<Shader>> cache;
    return cache;
}

void Shader::mark_pending_flush() {
    if (pending_flush) {
        return;
    }
    pending_flush = true;
    PendingShaders::instance().list_for(*this).emplace_back(this);
}

void Shader::flush_if_pending(RendererContext* context) {
    if (!pending_flush) {
        return;
    }
    auto& pending = PendingShaders::instance().list_for(*this);
    auto found = std::find(pending.begin(), pending.end(), this);
    ASSERT(found != pending.end());
    if (found != pending.end() - 1) {
        *found = pending.back();
    }
    pending.pop_back();
    rendered_index_count += flush_render_state(context);
    pending_flush = false;
}

std::uint64_t Shader::flush_render_state(RendererContext* context) {
    for (auto* queue = first_static_queue; queue != nullptr; queue = queue->next_within_state) {
        queue->finalize_index_ranges();
    }
    for (auto* queue = first_moveable_queue; queue != nullptr; queue = queue->next_within_state) {
        queue->finalize_index_ranges();
    }
    auto const drawn = context->render_shader_passes(this);
    first_static_queue = nullptr;
    static_queue_tail = &first_static_queue;
    first_moveable_queue = nullptr;
    moveable_queue_tail = &first_moveable_queue;
    for (auto* layout = first_queued_layout; layout != nullptr; layout = layout->next_with_queues) {
        layout->recycle_queues();
    }
    first_queued_layout = nullptr;
    return drawn;
}

std::shared_ptr<VertexBuffer> Shader::create_vertex_buffer() const {
    auto const usage = shader_vertex_buffer_usage(&setup.flags);
    return Renderer::instance()->create_shader_vertex_buffer(&setup.vertex_format, &usage);
}

std::shared_ptr<VertexInputLayout> Shader::find_or_create_vertex_input_layout(std::shared_ptr<VertexBuffer> const& vertex_buffer,
                                                                              std::int32_t base_vertex) {
    for (auto const& entry : vertex_input_layouts) {
        auto locked = entry.lock();
        if (locked && locked->vertex_buffer.get() == vertex_buffer.get() && locked->base_vertex == base_vertex) {
            return locked;
        }
    }
    auto layout = std::make_shared<VertexInputLayout>(shared_from_this(), vertex_buffer, base_vertex);
    vertex_input_layouts.emplace_back(layout);
    return layout;
}
}
