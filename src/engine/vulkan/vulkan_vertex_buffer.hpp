#pragma once

#include "engine/vertex_buffer.hpp"
#include "engine/vulkan/vulkan_buffer.hpp"

#include <cstdint>

namespace engine::vulkan {

struct VulkanVertexBuffer : VertexBuffer {
    static constexpr std::uint8_t LOCKED_FLAG = 0x1;
    static constexpr std::uint8_t RESIZED_FLAG = 0x2;

    VulkanBuffer buffer;

    VulkanVertexBuffer(VertexFormat const* source_format, VertexBufferUsage const* usage_flags);
    ~VulkanVertexBuffer() override;
    void upload() override;
    void commit_vertices(RendererContext* context, VertexBufferWriter* writer) override;
    VertexBufferWriter open_writer(RendererContext* context, VertexWriterMode const* mode, std::int32_t total_count) override;

    void release_buffer();
};

}
