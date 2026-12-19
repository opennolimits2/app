#include "engine/vulkan/vulkan_format_entry.hpp"

namespace engine::vulkan {

bool VulkanFormatEntry::usable() const {
    return format != VK_FORMAT_UNDEFINED;
}

bool VulkanFormatEntry::compressed() const {
    return block_extent > 1;
}

bool VulkanFormatEntry::depth_stencil() const {
    return (aspects & (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT)) != 0;
}

bool VulkanFormatEntry::sampled() const {
    return (features & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) != 0;
}

bool VulkanFormatEntry::linear_filter() const {
    return (features & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT) != 0;
}

bool VulkanFormatEntry::color_attachment() const {
    return (features & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT) != 0;
}

bool VulkanFormatEntry::blendable() const {
    return (features & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT) != 0;
}

bool VulkanFormatEntry::depth_stencil_attachment() const {
    return (features & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0;
}

bool VulkanFormatEntry::blit_source() const {
    return (features & VK_FORMAT_FEATURE_BLIT_SRC_BIT) != 0;
}

bool VulkanFormatEntry::blit_destination() const {
    return (features & VK_FORMAT_FEATURE_BLIT_DST_BIT) != 0;
}

std::uint32_t VulkanFormatEntry::row_bytes(std::uint32_t width) const {
    return ((width + block_extent - 1) / block_extent) * block_bytes;
}

std::uint32_t VulkanFormatEntry::row_texels(std::uint32_t width) const {
    return ((width + block_extent - 1) / block_extent) * block_extent;
}

std::uint32_t VulkanFormatEntry::level_bytes(std::uint32_t width, std::uint32_t height) const {
    return row_bytes(width) * ((height + block_extent - 1) / block_extent);
}

}
