#pragma once

#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_device_object.hpp"
#include "engine/vulkan/vulkan_image.hpp"
#include "engine/vulkan/vulkan_texture_kind.hpp"

#include <vk_mem_alloc.h>

#include <array>
#include <cstddef>

namespace engine::vulkan {

struct VulkanUploader;

struct VulkanFallbackTextures {
    struct Fallback {
        VulkanImage image;
        VulkanDeviceObject<VkImageView> view;
        VkImageLayout layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    };

    bool initialize(VkDevice device, VmaAllocator allocator, VulkanUploader& uploader, VkFormat depth_format, VkSampleCountFlagBits samples);
    void shutdown();
    Fallback const& fallback(VulkanTextureKind kind) const;

private:
    bool create(VkDevice device, VmaAllocator allocator, VulkanUploader& uploader, VulkanTextureKind kind, VkFormat format,
                VkSampleCountFlagBits samples);

    std::array<Fallback, 5> fallbacks;
};

}
