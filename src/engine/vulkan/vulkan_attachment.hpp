#pragma once

#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_image.hpp"

namespace engine::vulkan {

struct VulkanAttachment {
    VulkanImage* image = nullptr;
    VkImageView view = VK_NULL_HANDLE;
    VkImageAspectFlags aspects = VK_IMAGE_ASPECT_COLOR_BIT;
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;

    bool valid() const {
        return image != nullptr && view != VK_NULL_HANDLE;
    }
};

}
