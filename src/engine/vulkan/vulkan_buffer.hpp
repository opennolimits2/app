#pragma once

#include "engine/vulkan/vulkan.hpp"

#include <vk_mem_alloc.h>

#include <cstddef>
#include <cstdint>
#include <optional>

namespace engine::vulkan {

struct VulkanBuffer {
    enum class Access : std::uint8_t {
        host_write,
        device_preferred_host_write,
        host_read,
    };

    static std::optional<VulkanBuffer> create(VmaAllocator allocator, VkDeviceSize size, VkBufferUsageFlags usage, Access access);

    VulkanBuffer() = default;
    VulkanBuffer(VulkanBuffer&& other) noexcept;
    VulkanBuffer& operator=(VulkanBuffer&& other) noexcept;
    VulkanBuffer(VulkanBuffer const&) = delete;
    VulkanBuffer& operator=(VulkanBuffer const&) = delete;
    ~VulkanBuffer();

    VkBuffer get() const;
    std::byte* data() const;
    bool valid() const;
    void flush(VkDeviceSize offset, VkDeviceSize length) const;
    void invalidate(VkDeviceSize offset, VkDeviceSize length) const;
    void reset();

    VkDeviceSize size = 0;

private:
    VmaAllocator allocator = VK_NULL_HANDLE;
    VkBuffer buffer = VK_NULL_HANDLE;
    VmaAllocation allocation = VK_NULL_HANDLE;
    std::byte* mapped = nullptr;
};

}
