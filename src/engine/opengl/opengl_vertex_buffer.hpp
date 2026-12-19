#pragma once

#include "engine/opengl/opengl.hpp"
#include "engine/vertex_buffer.hpp"
#include "engine/vertex_buffer_bind_setup.hpp"
#include "engine/vertex_buffer_writer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine::opengl {
struct GLRendererContext;
struct InstanceStreamBinding;
struct GLVertexArray;

struct BindSetupVertexArray {
    std::shared_ptr<VertexBufferBindSetup const> bind_setup;
    std::unique_ptr<GLVertexArray> vertex_array;
};

struct VertexAttributeFormat {
    std::uint16_t type = 0;
    std::uint8_t size = 0;
    bool normalized = false;
};

struct GLVertexBuffer : VertexBuffer {
    GLuint buffer_name = 0;
    GLenum draw_usage = 0;
    std::vector<BindSetupVertexArray> bind_setup_vertex_arrays;
    std::array<VertexAttributeFormat, 0x20> attribute_formats = {};

    GLVertexBuffer(VertexFormat const* source_format, VertexBufferUsage const* usage_flags);
    ~GLVertexBuffer() override;
    void bind(GLRendererContext const* context, std::shared_ptr<VertexBufferBindSetup> const& bind_setup, InstanceStreamBinding const* instances);
    void set_attribute_pointers(VertexBufferBindSetup const& bind_setup, GLuint buffer, InstanceStreamBinding const* instances) const;
    void upload() override;
    void unlock_copy(VertexBufferWriter* writer);
    void commit_vertices(RendererContext* context, VertexBufferWriter* writer) override;
    VertexBufferWriter open_writer(RendererContext* context, VertexWriterMode const* mode, std::int32_t total_count) override;
};

}
