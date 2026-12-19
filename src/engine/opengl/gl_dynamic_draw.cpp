#include "engine/opengl/gl_dynamic_draw.hpp"

#include "engine/allege.hpp"
#include "engine/index_buffer.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl_draw.hpp"
#include "engine/shader.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <stdexcept>

namespace engine::opengl {
namespace {
constexpr std::uint32_t MINIMUM_STORAGE_LIMIT = 0x10000;
constexpr std::uint32_t APPLE_MINIMUM_STORAGE_LIMIT = 0x4000;
constexpr std::uint32_t PERSISTENT_STREAM_STORAGE_FACTOR = 15;
constexpr std::int32_t INDICES_PER_QUAD = 6;
constexpr std::int32_t QUAD_CAPACITY_SHIFT = 2;

std::unique_ptr<GLIndexBuffer> create_index_buffer_object() {
    return std::make_unique<GLIndexBuffer>(false);
}

IndexBuffer& begin_index_write(GLIndexBuffer* buffer, RendererContext*, std::int32_t count) {
    auto& index_buffer = *buffer;
    index_buffer.lock();
    index_buffer.resize(count);
    return index_buffer;
}

void fill_sequential_indices(GLIndexBuffer* buffer, RendererContext* context, std::int32_t count) {
    auto& index_buffer = begin_index_write(buffer, context, count);
    for (std::int32_t index = 0; index != count; ++index) {
        index_buffer.indices[index] = static_cast<std::uint16_t>(index);
    }
    index_buffer.unlock();
}

void fill_quad_indices(GLIndexBuffer* buffer, RendererContext* context, std::int32_t quad_count) {
    auto& index_buffer = begin_index_write(buffer, context, quad_count * INDICES_PER_QUAD);
    auto* indices = index_buffer.indices.data();
    for (std::int32_t quad = 0; quad != quad_count; ++quad) {
        auto const first = static_cast<std::uint16_t>(quad * 4);
        indices[0] = first;
        indices[1] = first | 1;
        indices[2] = first | 2;
        indices[3] = first;
        indices[4] = first | 2;
        indices[5] = first | 3;
        indices += INDICES_PER_QUAD;
    }
    index_buffer.unlock();
}

}

void GLDynamicDraw::flush_primitives() {
    auto& buffer = *this;
    auto const committed = vertex_stream->commit(buffer.primitive_size * buffer.primitive_count);
    auto* const context = buffer.context;
    buffer.cursor = buffer.storage.data();
    if (committed && buffer.primitive_count != 0 && buffer.shader != nullptr) {
        context->dynamic_draw = this;
        auto const rendered = buffer.shader->flush_render_state(context);
        context->dynamic_draw = nullptr;
        rendered_index_count += rendered;
    }
    buffer.primitive_type = DynamicPrimitiveType::none;
    buffer.primitive_capacity = 0;
    buffer.primitive_size = 0;
    buffer.primitive_count = 0;
    buffer.vertex_count = 0;
}

GLDynamicDraw::GLDynamicDraw(RendererContext* context) {
    if (!OpenGLRenderer::instance()->capabilities.vertex_buffer_object) {
        throw std::runtime_error("ARB_vertex_buffer_object not supported");
    }
    auto const primitive_size = maximum_primitive_size();
    auto limit = std::max(MINIMUM_STORAGE_LIMIT, primitive_size);
    auto* const renderer = OpenGLRenderer::instance();
    if (renderer->capabilities.buffer_storage && renderer->get_boolean(RendererBoolean::persistent_stream_buffers)) {
        vertex_stream.reset(create_buffer_storage_stream_buffer(StreamBufferMode::vertex, limit * PERSISTENT_STREAM_STORAGE_FACTOR, "DynamicDraw"));
    }
    if (vertex_stream == nullptr) {
        auto const minimum_limit = renderer->get_boolean(RendererBoolean::apple_vendor) ? APPLE_MINIMUM_STORAGE_LIMIT : MINIMUM_STORAGE_LIMIT;
        limit = std::max(minimum_limit, primitive_size);
        vertex_stream.reset(create_buffer_data_zero_stream_buffer(StreamBufferMode::vertex, limit));
    }
    set_storage_limit(limit);
    indices = create_index_buffer_object();
    fill_sequential_indices(indices.get(), context, static_cast<std::int32_t>(vertex_capacity));
    quad_indices = create_index_buffer_object();
    fill_quad_indices(quad_indices.get(), context, static_cast<std::int32_t>(vertex_capacity >> QUAD_CAPACITY_SHIFT));
    vertex_data_offset = 0;
    for (auto& entry : vertex_arrays) {
        entry.vertex_array = std::make_unique<GLVertexArray>();
        entry.attribute_mask = 0;
        entry.last_use = 0;
    }
}

GLDynamicDraw::~GLDynamicDraw() {
    if (primitive_type != DynamicPrimitiveType::none) {
        ASSERT(context != nullptr);

        flush_primitives();
    }
}

void GLDynamicDraw::begin_primitives(DynamicPrimitiveType primitive) {
    auto& buffer = *this;
    if (primitive == DynamicPrimitiveType::none || buffer.primitive_type != DynamicPrimitiveType::none) {
        return;
    }
    auto const vertex_size = static_cast<std::uint32_t>(buffer.vertex_size);
    switch (primitive) {
    case DynamicPrimitiveType::triangles:
        buffer.primitive_size = vertex_size * 3;
        buffer.primitive_capacity = buffer.triangle_capacity;
        break;
    case DynamicPrimitiveType::quads:
        buffer.primitive_size = vertex_size * 4;
        buffer.primitive_capacity = buffer.vertex_capacity / 4;
        break;
    case DynamicPrimitiveType::lines:
        buffer.primitive_size = vertex_size * 2;
        buffer.primitive_capacity = buffer.vertex_capacity / 2;
        break;
    case DynamicPrimitiveType::points:
        buffer.primitive_size = vertex_size;
        buffer.primitive_capacity = buffer.vertex_capacity;
        break;
    case DynamicPrimitiveType::triangle_strip:
        buffer.primitive_size = vertex_size * 4;
        buffer.primitive_capacity = 1;
        break;
    default:
        return;
    }
    buffer.primitive_count = 0;
    buffer.vertex_count = 0;
    buffer.cursor = buffer.storage.data();
    if (buffer.primitive_size == 0 || buffer.primitive_size > buffer.storage_limit) {
        return;
    }
    std::uint64_t mapped_size = 0;
    auto* const memory = vertex_stream->map(buffer.primitive_size, 0, &mapped_size, &stream_offset);
    auto const fitting = mapped_size / buffer.primitive_size;
    buffer.primitive_capacity = static_cast<std::uint32_t>(std::min<std::uint64_t>(fitting, buffer.primitive_capacity));
    if (memory == nullptr) {
        return;
    }
    vertex_data_offset = 0;
    buffer.primitive_type = primitive;
    buffer.cursor = static_cast<std::uint8_t*>(memory);
}

void GLDynamicDraw::end_primitives() {
    auto& buffer = *this;
    ASSERT(buffer.context != nullptr);

    if (buffer.primitive_type != DynamicPrimitiveType::none) {
        flush_primitives();
    }
}

}
