#include "engine/vulkan/vulkan_buffer.hpp"

#include "engine/vulkan/vulkan_memory_allocator.hpp"
#include "engine/vulkan/vulkan_result.hpp"

#include <utility>

namespace engine::vulkan {

std::optional<VulkanBuffer> VulkanBuffer::create(VmaAllocator allocator, VkDeviceSize size, VkBufferUsageFlags usage, Access access) {
    VkBufferCreateInfo const description = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = size,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    VmaAllocationCreateFlags flags = VMA_ALLOCATION_CREATE_MAPPED_BIT;
    switch (access) {
    case Access::host_write:
        flags |= VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT;
        break;
    case Access::device_preferred_host_write:
        flags |= VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_HOST_ACCESS_ALLOW_TRANSFER_INSTEAD_BIT;
        break;
    case Access::host_read:
        flags |= VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT;
        break;
    }
    VmaAllocationCreateInfo const allocation_description = {.flags = flags, .usage = VMA_MEMORY_USAGE_AUTO};
    VulkanBuffer created;
    VmaAllocationInfo information = {};
    if (!VulkanResult::succeeded(vmaCreateBuffer(allocator, &description, &allocation_description, &created.buffer, &created.allocation, &information),
                                 "vmaCreateBuffer")) {
        return std::nullopt;
    }
    created.allocator = allocator;
    created.size = size;
    created.mapped = static_cast<std::byte*>(information.pMappedData);
    return created;
}

VulkanBuffer::VulkanBuffer(VulkanBuffer&& other) noexcept
    : size(std::exchange(other.size, 0)), allocator(std::exchange(other.allocator, {})), buffer(std::exchange(other.buffer, {})),
      allocation(std::exchange(other.allocation, {})), mapped(std::exchange(other.mapped, nullptr)) {}

VulkanBuffer& VulkanBuffer::operator=(VulkanBuffer&& other) noexcept {
    if (this != &other) {
        reset();
        size = std::exchange(other.size, 0);
        allocator = std::exchange(other.allocator, {});
        buffer = std::exchange(other.buffer, {});
        allocation = std::exchange(other.allocation, {});
        mapped = std::exchange(other.mapped, nullptr);
    }
    return *this;
}

VulkanBuffer::~VulkanBuffer() {
    reset();
}

void VulkanBuffer::reset() {
    if (buffer != VK_NULL_HANDLE && VulkanMemoryAllocator::alive(allocator)) {
        vmaDestroyBuffer(allocator, buffer, allocation);
    }
    size = 0;
    allocator = VK_NULL_HANDLE;
    buffer = VK_NULL_HANDLE;
    allocation = VK_NULL_HANDLE;
    mapped = nullptr;
}

VkBuffer VulkanBuffer::get() const {
    return buffer;
}

std::byte* VulkanBuffer::data() const {
    return mapped;
}

bool VulkanBuffer::valid() const {
    return buffer != VK_NULL_HANDLE;
}

void VulkanBuffer::flush(VkDeviceSize offset, VkDeviceSize length) const {
    vmaFlushAllocation(allocator, allocation, offset, length);
}

void VulkanBuffer::invalidate(VkDeviceSize offset, VkDeviceSize length) const {
    vmaInvalidateAllocation(allocator, allocation, offset, length);
}

}
