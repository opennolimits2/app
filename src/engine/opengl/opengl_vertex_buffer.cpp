#include "engine/opengl/opengl_vertex_buffer.hpp"

#include "engine/allege.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl_resources.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace engine::opengl {
namespace {
constexpr std::size_t ARRAY_COUNT = 0x20;
constexpr std::uint8_t locked_flag = 0x1;

void rebind_array_buffer(GLuint buffer) {
    bound_array_buffer() = buffer;
    ++array_buffer_bind_count;
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
}
}

void GLVertexBuffer::upload() {
    if (!upload_pending) {
        return;
    }
    upload_pending = false;
    auto const size = static_cast<std::uint64_t>(stride) * static_cast<std::uint64_t>(static_cast<std::int64_t>(vertex_count));
    if (bound_array_buffer() != buffer_name) {
        rebind_array_buffer(buffer_name);
    }
    set_memory_size(size);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(size), vertices.empty() ? nullptr : vertices.data(), draw_usage);
    if (vertices.empty()) {
        return;
    }
    if (has_flag(usage, VertexBufferUsage::retain_vertices)) {
        return;
    }
    vertices = {};
}

void GLVertexBuffer::unlock_copy(VertexBufferWriter* writer) {
    lock_flags &= static_cast<std::uint8_t>(~locked_flag);
    ASSERT(vertices.data() == writer->locked_vertices);
    writer->locked_vertices = nullptr;
    writer->locked_vertex_count = 0;
    writer->stride = 0;
}

void GLVertexBuffer::commit_vertices(RendererContext*, VertexBufferWriter* writer) {
    unlock_copy(writer);
    bind_setup_vertex_arrays.clear();
}

VertexBufferWriter GLVertexBuffer::open_writer(RendererContext*, VertexWriterMode const* mode, std::int32_t total_count) {
    VertexBufferWriter writer;
    ASSERT((lock_flags & locked_flag) == 0);
    auto const open_mode = *mode;
    lock_flags |= locked_flag;
    if (!has_flag(usage, VertexBufferUsage::retain_vertices) && vertices.empty()) {
        auto const new_count = vertex_count == total_count || !has_flag(open_mode, VertexWriterMode::resize) ? vertex_count : total_count;
        auto const bytes = static_cast<std::uint64_t>(static_cast<std::int64_t>(new_count) * stride);
        vertices.resize(bytes);
        auto* const memory = vertices.data();
        if (!has_flag(open_mode, VertexWriterMode::discard)) {
            auto const kept = new_count < vertex_count ? new_count : vertex_count;
            auto const size = static_cast<std::uint64_t>(static_cast<std::int64_t>(kept) * stride);
            if (size != 0) {
                auto const previous = bound_array_buffer();
                if (previous != buffer_name) {
                    rebind_array_buffer(buffer_name);
                }
                glGetBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(size), memory);
                if (bound_array_buffer() != previous) {
                    rebind_array_buffer(previous);
                }
            }
        }
        vertex_count = new_count;
    } else if (has_flag(open_mode, VertexWriterMode::resize) && vertex_count != total_count) {
        resize_storage(total_count, has_flag(open_mode, VertexWriterMode::discard));
    }
    writer.fill(vertices.data(), &format, stride, vertex_count, array_offsets.data());
    if (vertex_count != 0) {
        upload_pending = true;
    }
    return writer;
}

GLVertexBuffer::GLVertexBuffer(VertexFormat const* source_format, VertexBufferUsage const* usage_flags) : VertexBuffer(source_format, usage_flags) {
    for (std::size_t array = 0; array < ARRAY_COUNT; ++array) {
        auto const array_format = source_format->array_formats[array];
        auto& attribute = attribute_formats[array];
        if (array_format >= VertexArrayFormat::one_float && array_format <= VertexArrayFormat::three_floats) {
            attribute = {.type = GL_FLOAT, .size = static_cast<std::uint8_t>(array_format), .normalized = false};
        } else if (array_format == VertexArrayFormat::four_floats) {
            attribute = {.type = GL_FLOAT, .size = 4, .normalized = false};
        } else if (array_format == VertexArrayFormat::four_normalized_bytes) {
            attribute = {.type = GL_UNSIGNED_BYTE, .size = 4, .normalized = true};
        } else {
            attribute = {.type = 0, .size = 0, .normalized = false};
        }
    }
    glGenBuffers(1, &buffer_name);
    if (has_flag(usage, VertexBufferUsage::dynamic_draw)) {
        draw_usage = GL_DYNAMIC_DRAW;
    } else if (has_flag(usage, VertexBufferUsage::static_draw)) {
        draw_usage = GL_STATIC_DRAW;
    } else {
        draw_usage = GL_STREAM_DRAW;
    }
}

GLVertexBuffer::~GLVertexBuffer() {
    bind_setup_vertex_arrays.clear();
    if (buffer_name != 0) {
        bool locked = false;
        auto* const context = RendererContext::acquire(OpenGLRenderer::instance(), &locked);
        release_array_buffer_binding(buffer_name);
        glDeleteBuffers(1, &buffer_name);
        buffer_name = 0;
        set_memory_size(0);
        context->release(locked);
    }
}
}
