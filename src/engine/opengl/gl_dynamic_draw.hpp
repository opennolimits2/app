#pragma once

#include "engine/dynamic_draw.hpp"
#include "engine/opengl/gl_index_buffer.hpp"
#include "engine/opengl/gl_renderer_context.hpp"
#include "engine/opengl/gl_stream_buffer_base.hpp"
#include "engine/opengl/opengl_draw.hpp"
#include "engine/opengl/opengl_vertex_buffer.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace engine::opengl {
struct GLDynamicDraw : DynamicDraw {
    std::unique_ptr<GLStreamBufferBase> vertex_stream;
    std::array<VertexArrayCacheEntry, 8> vertex_arrays;
    std::uint32_t use_counter = 0;
    std::uint64_t vertex_data_offset = 0;
    std::uint64_t stream_offset = 0;
    std::unique_ptr<GLIndexBuffer> quad_indices;
    std::unique_ptr<GLIndexBuffer> indices;

    explicit GLDynamicDraw(RendererContext* context);
    ~GLDynamicDraw() override;
    void begin_primitives(DynamicPrimitiveType primitive) override;
    void end_primitives() override;
    std::uint64_t draw(GLRendererContext const* context, VertexBufferBindSetup const& bind_setup);
    bool set_attribute_pointers(VertexBufferBindSetup const& bind_setup) const;
    void flush_primitives();
};
}
