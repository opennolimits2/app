#pragma once

#include "engine/renderer_shader_setup.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct RenderQueue;
struct RendererContext;
struct VertexBuffer;
struct VertexInputLayout;

struct Shader : std::enable_shared_from_this<Shader> {
    RenderQueue* first_static_queue = nullptr;
    RenderQueue** static_queue_tail = &first_static_queue;
    RenderQueue* first_moveable_queue = nullptr;
    RenderQueue** moveable_queue_tail = &first_moveable_queue;
    VertexInputLayout* first_queued_layout = nullptr;
    RendererShaderSetup setup;
    std::vector<std::weak_ptr<VertexInputLayout>> vertex_input_layouts;
    bool pending_flush = false;

    explicit Shader(RendererShaderSetup const& source_setup);
    ~Shader();
    bool matches(RendererShaderSetup const& other_setup) const;
    void append_static_queue(RenderQueue* queue);
    std::uint64_t flush_render_state(RendererContext* context);
    std::shared_ptr<VertexInputLayout> find_or_create_vertex_input_layout(std::shared_ptr<VertexBuffer> const& vertex_buffer, std::int32_t base_vertex);
    void mark_pending_flush();
    void flush_if_pending(RendererContext* context);
    std::shared_ptr<VertexBuffer> create_vertex_buffer() const;
};

std::vector<std::weak_ptr<Shader>>& shader_cache();

}
