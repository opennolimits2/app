#pragma once

#include "engine/pixel_format.hpp"
#include "engine/vulkan/vulkan.hpp"

#include <cstdint>

namespace engine::vulkan {

struct VulkanFormatEntry {
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkComponentMapping swizzle = {
        .r = VK_COMPONENT_SWIZZLE_IDENTITY,
        .g = VK_COMPONENT_SWIZZLE_IDENTITY,
        .b = VK_COMPONENT_SWIZZLE_IDENTITY,
        .a = VK_COMPONENT_SWIZZLE_IDENTITY,
    };
    VkImageAspectFlags aspects = VK_IMAGE_ASPECT_COLOR_BIT;
    PixelFormat upload_format = PixelFormat::none;
    std::uint32_t block_bytes = 0;
    std::uint32_t block_extent = 1;
    std::int32_t depth_bits = 0;
    std::int32_t stencil_bits = 0;
    bool swaps_red_and_blue = false;
    VkFormatFeatureFlags features = 0;

    bool usable() const;
    bool compressed() const;
    bool depth_stencil() const;
    bool sampled() const;
    bool linear_filter() const;
    bool color_attachment() const;
    bool blendable() const;
    bool depth_stencil_attachment() const;
    bool blit_source() const;
    bool blit_destination() const;
    std::uint32_t row_bytes(std::uint32_t width) const;
    std::uint32_t row_texels(std::uint32_t width) const;
    std::uint32_t level_bytes(std::uint32_t width, std::uint32_t height) const;
};

}
