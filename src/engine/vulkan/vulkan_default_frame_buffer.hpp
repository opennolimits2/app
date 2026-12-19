#pragma once

#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_attachment.hpp"
#include "engine/vulkan/vulkan_device_object.hpp"
#include "engine/vulkan/vulkan_image.hpp"

#include <vk_mem_alloc.h>

#include <optional>

namespace engine::vulkan {

struct VulkanDefaultFrameBuffer {
    static constexpr VkFormat COLOR_FORMAT = VK_FORMAT_R8G8B8A8_SRGB;
    static constexpr VkFormat RAW_COLOR_FORMAT = VK_FORMAT_R8G8B8A8_UNORM;

    static std::optional<VulkanDefaultFrameBuffer> create(VkDevice device, VmaAllocator allocator, VkExtent2D extent, VkFormat depth_format);

    static VkImageAspectFlags depth_aspects(VkFormat format);

    void clear(VkCommandBuffer commands, VkClearColorValue const& color);
    VulkanAttachment color_attachment();
    VulkanAttachment depth_attachment();

    VulkanImage color;
    VulkanDeviceObject<VkImageView> color_view;
    VulkanDeviceObject<VkImageView> raw_color_view;
    VulkanImage depth;
    VulkanDeviceObject<VkImageView> depth_view;
    VkExtent2D extent = {};
};

}
