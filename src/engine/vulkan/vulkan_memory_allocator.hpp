#pragma once

#include "engine/vulkan/vulkan.hpp"

#include <vk_mem_alloc.h>

#include <optional>

namespace engine::vulkan {

struct VulkanPhysicalDevice;

struct VulkanMemoryAllocator {
    static std::optional<VulkanMemoryAllocator> create(VkInstance instance, VulkanPhysicalDevice const& physical_device, VkDevice device);

    VulkanMemoryAllocator() = default;
    VulkanMemoryAllocator(VulkanMemoryAllocator&& other) noexcept;
    VulkanMemoryAllocator& operator=(VulkanMemoryAllocator&& other) noexcept;
    VulkanMemoryAllocator(VulkanMemoryAllocator const&) = delete;
    VulkanMemoryAllocator& operator=(VulkanMemoryAllocator const&) = delete;
    ~VulkanMemoryAllocator();

    VmaAllocator get() const;

private:
    explicit VulkanMemoryAllocator(VmaAllocator created);
    void reset();

    VmaAllocator allocator = VK_NULL_HANDLE;
};

}
