#include "engine/vulkan/vulkan_index_buffer.hpp"

#include "engine/log_function.hpp"
#include "engine/vulkan/vulkan_renderer.hpp"

#include <utility>

namespace engine::vulkan {

VulkanIndexBuffer::VulkanIndexBuffer(bool pooled) : IndexBuffer(pooled) {}

VulkanIndexBuffer::~VulkanIndexBuffer() {
    release_buffer();
}

void VulkanIndexBuffer::lock() {
    locked = true;
}

void VulkanIndexBuffer::unlock() {
    if (!locked) {
        return;
    }
    auto const size = static_cast<std::uint64_t>(static_cast<std::int64_t>(count) * 2);
    if (!buffer.valid() || size != byte_size) {
        release_buffer();
        byte_size = size;
    }
    upload_pending = true;
    locked = false;
}

void VulkanIndexBuffer::upload_if_pending() {
    if (!upload_pending) {
        return;
    }
    upload();
}

void VulkanIndexBuffer::upload() {
    upload_pending = false;
    if (byte_size == 0 || indices.empty()) {
        return;
    }
    auto* const renderer = VulkanRenderer::instance();
    auto created = VulkanBuffer::create(renderer->allocator_handle(), byte_size, VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                        VulkanBuffer::Access::device_preferred_host_write);
    if (!created.has_value()) {
        log_error("Failed to create index buffer\n");
        return;
    }
    renderer->uploader.upload_to_buffer(*created, 0, indices.data(), byte_size);
    if (buffer.valid()) {
        renderer->deletion_queue.retire(std::move(buffer));
    }
    buffer = std::move(*created);
    account_uploaded_size(static_cast<std::int64_t>(byte_size));
}

void VulkanIndexBuffer::release_buffer() {
    if (!buffer.valid()) {
        return;
    }
    if (auto* const renderer = VulkanRenderer::instance(); renderer != nullptr) {
        renderer->deletion_queue.retire(std::move(buffer));
    }
    buffer.reset();
    account_uploaded_size(0);
}

}
