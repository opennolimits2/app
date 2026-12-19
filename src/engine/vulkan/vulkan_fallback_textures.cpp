#include "engine/vulkan/vulkan_fallback_textures.hpp"

#include "engine/vulkan/vulkan_result.hpp"
#include "engine/vulkan/vulkan_uploader.hpp"

#include <utility>

namespace engine::vulkan {

bool VulkanFallbackTextures::initialize(VkDevice device, VmaAllocator allocator, VulkanUploader& uploader, VkFormat depth_format,
                                        VkSampleCountFlagBits samples) {
    return create(device, allocator, uploader, VulkanTextureKind::two_dimensional, VK_FORMAT_R8G8B8A8_UNORM, VK_SAMPLE_COUNT_1_BIT) &&
           create(device, allocator, uploader, VulkanTextureKind::cube, VK_FORMAT_R8G8B8A8_UNORM, VK_SAMPLE_COUNT_1_BIT) &&
           create(device, allocator, uploader, VulkanTextureKind::shadow, depth_format, VK_SAMPLE_COUNT_1_BIT) &&
           create(device, allocator, uploader, VulkanTextureKind::multisampled, VK_FORMAT_R8G8B8A8_UNORM, samples);
}

void VulkanFallbackTextures::shutdown() {
    for (auto& entry : fallbacks) {
        entry.view.reset();
        entry.image.reset();
    }
}

VulkanFallbackTextures::Fallback const& VulkanFallbackTextures::fallback(VulkanTextureKind kind) const {
    return fallbacks[static_cast<std::size_t>(kind)];
}

bool VulkanFallbackTextures::create(VkDevice device, VmaAllocator allocator, VulkanUploader& uploader, VulkanTextureKind kind, VkFormat format,
                                    VkSampleCountFlagBits samples) {
    auto const cube = kind == VulkanTextureKind::cube;
    auto const depth = kind == VulkanTextureKind::shadow;
    auto const multisampled = kind == VulkanTextureKind::multisampled;
    VkImageCreateInfo const description = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .flags = cube ? VkImageCreateFlags{VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT} : VkImageCreateFlags{0},
        .imageType = VK_IMAGE_TYPE_2D,
        .format = format,
        .extent = {.width = 1, .height = 1, .depth = 1},
        .mipLevels = 1,
        .arrayLayers = cube ? 6u : 1u,
        .samples = samples,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                 (depth ? VkImageUsageFlags{VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT} : VkImageUsageFlags{0}) |
                 (multisampled ? VkImageUsageFlags{VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT} : VkImageUsageFlags{0}),
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    auto image = VulkanImage::create(allocator, description, false);
    if (!image.has_value()) {
        return false;
    }
    auto const aspects = depth ? VkImageAspectFlags{VK_IMAGE_ASPECT_DEPTH_BIT} : VkImageAspectFlags{VK_IMAGE_ASPECT_COLOR_BIT};
    auto const layout = depth ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    auto const prepared = multisampled ? uploader.transition_image(*image, aspects, layout) : uploader.clear_image(*image, aspects, layout);
    if (!prepared) {
        return false;
    }
    VkImageViewCreateInfo const view_description = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = image->get(),
        .viewType = cube ? VK_IMAGE_VIEW_TYPE_CUBE : VK_IMAGE_VIEW_TYPE_2D,
        .format = format,
        .subresourceRange = {.aspectMask = aspects, .levelCount = 1, .layerCount = cube ? 6u : 1u},
    };
    VkImageView view = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkCreateImageView(device, &view_description, nullptr, &view), "vkCreateImageView")) {
        return false;
    }
    auto& entry = fallbacks[static_cast<std::size_t>(kind)];
    entry.image = std::move(*image);
    entry.view = VulkanDeviceObject<VkImageView>(device, view, vkDestroyImageView);
    entry.layout = layout;
    return true;
}

}
