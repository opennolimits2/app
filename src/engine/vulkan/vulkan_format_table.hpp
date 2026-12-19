#pragma once

#include "engine/pixel_format.hpp"
#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_format_entry.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::vulkan {

struct VulkanFormatTable {
    static constexpr std::size_t PIXEL_FORMAT_COUNT = 28;

    void initialize(VkPhysicalDevice physical_device);
    VulkanFormatEntry const& entry(PixelFormat format, bool srgb) const;
    void log() const;
    static char const* format_name(VkFormat format);
    static std::uint32_t texel_bytes(VkFormat format);

private:
    struct Candidate {
        VkFormat format = VK_FORMAT_UNDEFINED;
        PixelFormat upload_format = PixelFormat::none;
        std::uint32_t block_bytes = 0;
        bool swaps_red_and_blue = false;
        VkComponentMapping swizzle = {
            .r = VK_COMPONENT_SWIZZLE_IDENTITY,
            .g = VK_COMPONENT_SWIZZLE_IDENTITY,
            .b = VK_COMPONENT_SWIZZLE_IDENTITY,
            .a = VK_COMPONENT_SWIZZLE_IDENTITY,
        };
        std::int32_t depth_bits = 0;
        std::int32_t stencil_bits = 0;
        VkImageAspectFlags aspects = VK_IMAGE_ASPECT_COLOR_BIT;
        std::uint32_t block_extent = 1;
    };

    static Candidate color_candidate(VkFormat format, PixelFormat upload_format, std::uint32_t block_bytes);
    static Candidate compressed_candidate(VkFormat format, PixelFormat upload_format, std::uint32_t block_bytes);
    static Candidate depth_candidate(VkFormat format, PixelFormat upload_format, std::uint32_t block_bytes, std::int32_t depth_bits,
                                     std::int32_t stencil_bits);
    static std::vector<Candidate> format_candidates(PixelFormat format, bool srgb);
    VulkanFormatEntry resolve(VkPhysicalDevice physical_device, PixelFormat format, bool srgb) const;

    std::array<std::array<VulkanFormatEntry, 2>, PIXEL_FORMAT_COUNT> entries = {};
};

}
