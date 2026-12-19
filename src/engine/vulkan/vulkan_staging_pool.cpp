#include "engine/vulkan/vulkan_staging_pool.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

namespace engine::vulkan {

void VulkanStagingPool::initialize(VmaAllocator owning_allocator) {
    allocator = owning_allocator;
    chunks.clear();
}

void VulkanStagingPool::shutdown() {
    chunks.clear();
    allocator = VK_NULL_HANDLE;
}

VkDeviceSize VulkanStagingPool::total_bytes() const {
    VkDeviceSize total = 0;
    for (auto const& chunk : chunks) {
        total += chunk.buffer.size;
    }
    return total;
}

void VulkanStagingPool::release_idle_chunks(std::uint64_t completed_value) {
    std::size_t retained = 0;
    std::erase_if(chunks, [&](Chunk const& chunk) {
        if (chunk.last_use > completed_value) {
            return false;
        }
        if (chunk.buffer.size > CHUNK_BYTES) {
            return true;
        }
        ++retained;
        return retained > RETAINED_CHUNK_COUNT;
    });
}

VulkanStagingPool::Chunk* VulkanStagingPool::reserve(VkDeviceSize size, std::uint64_t completed_value) {
    for (auto& chunk : chunks) {
        if (chunk.last_use <= completed_value) {
            chunk.used = 0;
        }
        if (chunk.used + size <= chunk.buffer.size) {
            return &chunk;
        }
    }
    auto created = VulkanBuffer::create(allocator, std::max(size, CHUNK_BYTES), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VulkanBuffer::Access::host_write);
    if (!created.has_value() || created->data() == nullptr) {
        return nullptr;
    }
    chunks.push_back({.buffer = std::move(*created)});
    return &chunks.back();
}

std::optional<VulkanStagingPool::Allocation> VulkanStagingPool::stage(std::span<std::byte const> data, std::uint64_t pending_value,
                                                                       std::uint64_t completed_value) {
    auto const size = static_cast<VkDeviceSize>(data.size());
    auto const reserved = (size + OFFSET_ALIGNMENT - 1) / OFFSET_ALIGNMENT * OFFSET_ALIGNMENT;
    release_idle_chunks(completed_value);
    auto* const chunk = reserve(reserved, completed_value);
    if (chunk == nullptr) {
        return std::nullopt;
    }
    auto const offset = chunk->used;
    std::memcpy(chunk->buffer.data() + offset, data.data(), data.size());
    chunk->buffer.flush(offset, size);
    chunk->used += reserved;
    chunk->last_use = pending_value;
    return Allocation{.buffer = chunk->buffer.get(), .offset = offset};
}

}
