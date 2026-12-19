#pragma once

#include "engine/vulkan/vulkan.hpp"

#include <vk_mem_alloc.h>

#include <cstdint>
#include <optional>
#include <span>

namespace engine::vulkan {

struct VulkanImage {
    static std::optional<VulkanImage> create(VmaAllocator allocator, VkImageCreateInfo const& description, bool lazily_allocated);
    static VkPipelineStageFlags2 stage_flags(VkImageLayout layout);
    static VkAccessFlags2 access_flags(VkImageLayout layout);

    VulkanImage() = default;
    VulkanImage(VulkanImage&& other) noexcept;
    VulkanImage& operator=(VulkanImage&& other) noexcept;
    VulkanImage(VulkanImage const&) = delete;
    VulkanImage& operator=(VulkanImage const&) = delete;
    ~VulkanImage();

    VkImage get() const;
    void transition(VkCommandBuffer commands, VkImageLayout target, VkImageAspectFlags aspects);
    void copy_from_buffer(VkCommandBuffer commands, VkBuffer source, VkImageAspectFlags aspects, std::span<VkBufferImageCopy const> regions);
    void reset();

    VkFormat format = VK_FORMAT_UNDEFINED;
    VkExtent3D extent = {};
    std::uint32_t level_count = 1;
    std::uint32_t layer_count = 1;
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
    VkCommandBuffer last_transition_commands = VK_NULL_HANDLE;

private:
    VmaAllocator allocator = VK_NULL_HANDLE;
    VkImage image = VK_NULL_HANDLE;
    VmaAllocation allocation = VK_NULL_HANDLE;
};

}
