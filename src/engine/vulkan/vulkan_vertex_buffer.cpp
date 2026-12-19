#include "engine/vulkan/vulkan_vertex_buffer.hpp"

#include "engine/flags.hpp"
#include "engine/log_function.hpp"
#include "engine/vulkan/vulkan_renderer.hpp"

#include <algorithm>
#include <utility>

namespace engine::vulkan {

VulkanVertexBuffer::VulkanVertexBuffer(VertexFormat const* source_format, VertexBufferUsage const* usage_flags) : VertexBuffer(source_format, usage_flags) {}

VulkanVertexBuffer::~VulkanVertexBuffer() {
    release_buffer();
}

void VulkanVertexBuffer::release_buffer() {
    if (!buffer.valid()) {
        return;
    }
    if (auto* const renderer = VulkanRenderer::instance(); renderer != nullptr) {
        renderer->deletion_queue.retire(std::move(buffer));
    }
    buffer.reset();
    set_memory_size(0);
}

void VulkanVertexBuffer::upload() {
    if (!upload_pending) {
        return;
    }
    auto* const renderer = VulkanRenderer::instance();
    upload_pending = false;
    auto const size = static_cast<std::uint64_t>(static_cast<std::int64_t>(vertex_count)) * stride;
    if (size == 0) {
        if (!vertices.empty() && !has_flag(usage, VertexBufferUsage::retain_vertices)) {
            vertices = {};
        }
        return;
    }
    if (vertices.empty()) {
        return;
    }
    auto created = VulkanBuffer::create(renderer->allocator_handle(), size, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                        VulkanBuffer::Access::device_preferred_host_write);
    if (!created.has_value()) {
        log_error("Failed to create vertex buffer\n");
        return;
    }
    renderer->uploader.upload_to_buffer(*created, 0, vertices.data(), size);
    if (buffer.valid()) {
        renderer->deletion_queue.retire(std::move(buffer));
    }
    buffer = std::move(*created);
    set_memory_size(size);
    if (!has_flag(usage, VertexBufferUsage::retain_vertices)) {
        vertices = {};
    }
}

void VulkanVertexBuffer::commit_vertices(RendererContext*, VertexBufferWriter* writer) {
    lock_flags &= static_cast<std::uint8_t>(~LOCKED_FLAG);
    writer->locked_vertices = nullptr;
    writer->locked_vertex_count = 0;
    writer->stride = 0;
    upload_pending = true;
    if ((lock_flags & RESIZED_FLAG) == 0) {
        return;
    }
    release_buffer();
    lock_flags &= static_cast<std::uint8_t>(~RESIZED_FLAG);
}

VertexBufferWriter VulkanVertexBuffer::open_writer(RendererContext*, VertexWriterMode const* mode, std::int32_t total_count) {
    VertexBufferWriter writer;
    auto* const renderer = VulkanRenderer::instance();
    auto const open_mode = *mode;
    auto const resize = has_flag(open_mode, VertexWriterMode::resize);
    auto const discard = has_flag(open_mode, VertexWriterMode::discard);
    lock_flags |= LOCKED_FLAG;
    if (!has_flag(usage, VertexBufferUsage::retain_vertices) && vertices.empty()) {
        auto count = vertex_count;
        if (resize && total_count != count) {
            count = total_count;
            lock_flags |= RESIZED_FLAG;
        }
        if (static_cast<std::uint64_t>(stride) * static_cast<std::uint64_t>(static_cast<std::int64_t>(count)) != 0) {
            vertices.resize(static_cast<std::size_t>(static_cast<std::int64_t>(count) * stride));
        }
        if (!discard && buffer.valid()) {
            auto const kept = std::min(count, vertex_count);
            auto const size = static_cast<std::size_t>(static_cast<std::int64_t>(kept) * stride);
            if (size != 0) {
                renderer->uploader.read_from_buffer(buffer, 0, vertices.data(), size);
            }
        }
        vertex_count = count;
    } else if (resize && total_count != vertex_count) {
        resize_storage(total_count, discard);
        release_buffer();
        lock_flags |= RESIZED_FLAG;
    }
    writer.fill(vertices.data(), &format, stride, vertex_count, array_offsets.data());
    return writer;
}

}
