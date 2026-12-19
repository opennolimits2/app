#include "engine/vulkan/vulkan_format_table.hpp"

#include "engine/log_function.hpp"
#include "engine/texture_creation.hpp"

namespace engine::vulkan {

namespace {

constexpr VkComponentMapping LUMINANCE = {
    .r = VK_COMPONENT_SWIZZLE_R,
    .g = VK_COMPONENT_SWIZZLE_R,
    .b = VK_COMPONENT_SWIZZLE_R,
    .a = VK_COMPONENT_SWIZZLE_ONE,
};

constexpr VkComponentMapping LUMINANCE_ALPHA = {
    .r = VK_COMPONENT_SWIZZLE_R,
    .g = VK_COMPONENT_SWIZZLE_R,
    .b = VK_COMPONENT_SWIZZLE_R,
    .a = VK_COMPONENT_SWIZZLE_G,
};

constexpr VkComponentMapping OPAQUE_ALPHA = {
    .r = VK_COMPONENT_SWIZZLE_IDENTITY,
    .g = VK_COMPONENT_SWIZZLE_IDENTITY,
    .b = VK_COMPONENT_SWIZZLE_IDENTITY,
    .a = VK_COMPONENT_SWIZZLE_ONE,
};

constexpr VkComponentMapping IDENTITY = {
    .r = VK_COMPONENT_SWIZZLE_IDENTITY,
    .g = VK_COMPONENT_SWIZZLE_IDENTITY,
    .b = VK_COMPONENT_SWIZZLE_IDENTITY,
    .a = VK_COMPONENT_SWIZZLE_IDENTITY,
};

}

VulkanFormatTable::Candidate VulkanFormatTable::color_candidate(VkFormat format, PixelFormat upload_format, std::uint32_t block_bytes) {
    return {.format = format, .upload_format = upload_format, .block_bytes = block_bytes};
}

VulkanFormatTable::Candidate VulkanFormatTable::compressed_candidate(VkFormat format, PixelFormat upload_format, std::uint32_t block_bytes) {
    return {.format = format, .upload_format = upload_format, .block_bytes = block_bytes, .block_extent = 4};
}

VulkanFormatTable::Candidate VulkanFormatTable::depth_candidate(VkFormat format, PixelFormat upload_format, std::uint32_t block_bytes,
                                                                std::int32_t depth_bits, std::int32_t stencil_bits) {
    VkImageAspectFlags aspects = VK_IMAGE_ASPECT_DEPTH_BIT;
    if (stencil_bits != 0) {
        aspects |= VK_IMAGE_ASPECT_STENCIL_BIT;
    }
    return {
        .format = format,
        .upload_format = upload_format,
        .block_bytes = block_bytes,
        .depth_bits = depth_bits,
        .stencil_bits = stencil_bits,
        .aspects = aspects,
    };
}

std::vector<VulkanFormatTable::Candidate> VulkanFormatTable::format_candidates(PixelFormat format, bool srgb) {
    auto const color_pair = [srgb](VkComponentMapping swizzle) {
        auto first = color_candidate(srgb ? VK_FORMAT_B8G8R8A8_SRGB : VK_FORMAT_B8G8R8A8_UNORM, PixelFormat::bgra8, 4);
        first.swaps_red_and_blue = true;
        first.swizzle = swizzle;
        auto second = color_candidate(srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM, PixelFormat::rgba8, 4);
        second.swizzle = swizzle;
        return std::vector<Candidate>{first, second};
    };
    switch (format) {
    case PixelFormat::luminance8: {
        auto candidate = color_candidate(VK_FORMAT_R8_UNORM, PixelFormat::r8, 1);
        candidate.swizzle = LUMINANCE;
        return {candidate};
    }
    case PixelFormat::luminance8_alpha8: {
        auto candidate = color_candidate(VK_FORMAT_R8G8_UNORM, PixelFormat::rg8, 2);
        candidate.swizzle = LUMINANCE_ALPHA;
        return {candidate};
    }
    case PixelFormat::luminance16: {
        auto candidate = color_candidate(VK_FORMAT_R16_UNORM, PixelFormat::r16, 2);
        candidate.swizzle = LUMINANCE;
        return {candidate};
    }
    case PixelFormat::r8:
        return {color_candidate(VK_FORMAT_R8_UNORM, PixelFormat::r8, 1)};
    case PixelFormat::rg8:
        return {color_candidate(VK_FORMAT_R8G8_UNORM, PixelFormat::rg8, 2)};
    case PixelFormat::r16:
        return {color_candidate(VK_FORMAT_R16_UNORM, PixelFormat::r16, 2)};
    case PixelFormat::rgbx8:
        return color_pair(OPAQUE_ALPHA);
    case PixelFormat::rgba8:
    case PixelFormat::bgra8:
        return color_pair(IDENTITY);
    case PixelFormat::rgb10a2:
        return {color_candidate(VK_FORMAT_A2B10G10R10_UNORM_PACK32, PixelFormat::rgb10a2, 4)};
    case PixelFormat::rg16_float:
        return {color_candidate(VK_FORMAT_R16G16_SFLOAT, PixelFormat::rg16_float, 4)};
    case PixelFormat::rgba16_float:
        return {color_candidate(VK_FORMAT_R16G16B16A16_SFLOAT, PixelFormat::rgba16_float, 8)};
    case PixelFormat::r32_float:
        return {color_candidate(VK_FORMAT_R32_SFLOAT, PixelFormat::r32_float, 4)};
    case PixelFormat::rg32_float:
        return {color_candidate(VK_FORMAT_R32G32_SFLOAT, PixelFormat::rg32_float, 8)};
    case PixelFormat::rgba32_float:
        return {color_candidate(VK_FORMAT_R32G32B32A32_SFLOAT, PixelFormat::rgba32_float, 16)};
    case PixelFormat::depth16:
        return {depth_candidate(VK_FORMAT_D16_UNORM, PixelFormat::depth16, 2, 16, 0)};
    case PixelFormat::depth24:
        return {depth_candidate(VK_FORMAT_X8_D24_UNORM_PACK32, PixelFormat::depth24, 4, 24, 0),
                depth_candidate(VK_FORMAT_D32_SFLOAT, PixelFormat::depth32_float, 4, 32, 0)};
    case PixelFormat::depth32_float:
        return {depth_candidate(VK_FORMAT_D32_SFLOAT, PixelFormat::depth32_float, 4, 32, 0)};
    case PixelFormat::depth24_stencil8:
        return {depth_candidate(VK_FORMAT_D24_UNORM_S8_UINT, PixelFormat::depth24_stencil8, 4, 24, 8),
                depth_candidate(VK_FORMAT_D32_SFLOAT_S8_UINT, PixelFormat::depth24_stencil8, 8, 32, 8)};
    case PixelFormat::dxt1:
    case PixelFormat::dxt1a:
        return {compressed_candidate(srgb ? VK_FORMAT_BC1_RGBA_SRGB_BLOCK : VK_FORMAT_BC1_RGBA_UNORM_BLOCK, PixelFormat::dxt1, 8)};
    case PixelFormat::dxt3:
        return {compressed_candidate(srgb ? VK_FORMAT_BC2_SRGB_BLOCK : VK_FORMAT_BC2_UNORM_BLOCK, PixelFormat::dxt3, 16)};
    case PixelFormat::dxt5:
        return {compressed_candidate(srgb ? VK_FORMAT_BC3_SRGB_BLOCK : VK_FORMAT_BC3_UNORM_BLOCK, PixelFormat::dxt5, 16)};
    case PixelFormat::bc4:
        return {compressed_candidate(VK_FORMAT_BC4_UNORM_BLOCK, PixelFormat::bc4, 8)};
    case PixelFormat::bc5:
        return {compressed_candidate(VK_FORMAT_BC5_UNORM_BLOCK, PixelFormat::bc5, 16)};
    default:
        return {};
    }
}

VulkanFormatEntry VulkanFormatTable::resolve(VkPhysicalDevice physical_device, PixelFormat format, bool srgb) const {
    for (auto const& candidate : format_candidates(format, srgb)) {
        VkFormatProperties properties = {};
        vkGetPhysicalDeviceFormatProperties(physical_device, candidate.format, &properties);
        auto const features = properties.optimalTilingFeatures;
        auto const depth = candidate.depth_bits != 0;
        auto const supported = depth ? (features & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0 : (features & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) != 0;
        if (!supported) {
            continue;
        }
        return {
            .format = candidate.format,
            .swizzle = candidate.swizzle,
            .aspects = candidate.aspects,
            .upload_format = candidate.upload_format,
            .block_bytes = candidate.block_bytes,
            .block_extent = candidate.block_extent,
            .depth_bits = candidate.depth_bits,
            .stencil_bits = candidate.stencil_bits,
            .swaps_red_and_blue = candidate.swaps_red_and_blue,
            .features = features,
        };
    }
    return {};
}

void VulkanFormatTable::initialize(VkPhysicalDevice physical_device) {
    for (std::size_t format = 1; format < PIXEL_FORMAT_COUNT; ++format) {
        for (std::size_t srgb = 0; srgb < 2; ++srgb) {
            entries[format][srgb] = resolve(physical_device, static_cast<PixelFormat>(format), srgb != 0);
        }
    }
}

VulkanFormatEntry const& VulkanFormatTable::entry(PixelFormat format, bool srgb) const {
    auto const index = static_cast<std::size_t>(format);
    return entries[index < PIXEL_FORMAT_COUNT ? index : 0][srgb ? 1 : 0];
}

void VulkanFormatTable::log() const {
    log_detail("Vulkan format table (PixelFormat, srgb, VkFormat, sampled, filter, color attachment, blend, depth stencil attachment, blit source, blit "
               "destination):\n");
    for (std::size_t format = 1; format < PIXEL_FORMAT_COUNT; ++format) {
        for (std::size_t srgb = 0; srgb < 2; ++srgb) {
            auto const& current = entries[format][srgb];
            if (srgb == 1 && entries[format][0].format == current.format) {
                continue;
            }
            auto const name = pixel_format_name(static_cast<PixelFormat>(format));
            if (!current.usable()) {
                log_detail("  %-18s srgb %d -> unsupported\n", name.c_str(), static_cast<int>(srgb));
                continue;
            }
            log_detail("  %-18s srgb %d -> %-34s sampled %d filter %d color %d blend %d depth %d blit %d/%d%s\n", name.c_str(), static_cast<int>(srgb),
                       format_name(current.format), static_cast<int>(current.sampled()), static_cast<int>(current.linear_filter()),
                       static_cast<int>(current.color_attachment()), static_cast<int>(current.blendable()),
                       static_cast<int>(current.depth_stencil_attachment()), static_cast<int>(current.blit_source()),
                       static_cast<int>(current.blit_destination()), current.swaps_red_and_blue ? " (blue first)" : "");
        }
    }
}

std::uint32_t VulkanFormatTable::texel_bytes(VkFormat format) {
    switch (format) {
    case VK_FORMAT_R8_UNORM:
        return 1;
    case VK_FORMAT_R8G8_UNORM:
    case VK_FORMAT_R16_UNORM:
        return 2;
    case VK_FORMAT_R8G8B8A8_UNORM:
    case VK_FORMAT_R8G8B8A8_SRGB:
    case VK_FORMAT_B8G8R8A8_UNORM:
    case VK_FORMAT_B8G8R8A8_SRGB:
    case VK_FORMAT_A2B10G10R10_UNORM_PACK32:
    case VK_FORMAT_R16G16_SFLOAT:
    case VK_FORMAT_R32_SFLOAT:
        return 4;
    case VK_FORMAT_R16G16B16A16_SFLOAT:
    case VK_FORMAT_R32G32_SFLOAT:
        return 8;
    case VK_FORMAT_R32G32B32A32_SFLOAT:
        return 16;
    default:
        return 0;
    }
}

char const* VulkanFormatTable::format_name(VkFormat format) {
    switch (format) {
    case VK_FORMAT_R8_UNORM:
        return "R8_UNORM";
    case VK_FORMAT_R8G8_UNORM:
        return "R8G8_UNORM";
    case VK_FORMAT_R16_UNORM:
        return "R16_UNORM";
    case VK_FORMAT_R8G8B8A8_UNORM:
        return "R8G8B8A8_UNORM";
    case VK_FORMAT_R8G8B8A8_SRGB:
        return "R8G8B8A8_SRGB";
    case VK_FORMAT_B8G8R8A8_UNORM:
        return "B8G8R8A8_UNORM";
    case VK_FORMAT_B8G8R8A8_SRGB:
        return "B8G8R8A8_SRGB";
    case VK_FORMAT_A2B10G10R10_UNORM_PACK32:
        return "A2B10G10R10_UNORM_PACK32";
    case VK_FORMAT_R16G16_SFLOAT:
        return "R16G16_SFLOAT";
    case VK_FORMAT_R16G16B16A16_SFLOAT:
        return "R16G16B16A16_SFLOAT";
    case VK_FORMAT_R32_SFLOAT:
        return "R32_SFLOAT";
    case VK_FORMAT_R32G32_SFLOAT:
        return "R32G32_SFLOAT";
    case VK_FORMAT_R32G32B32A32_SFLOAT:
        return "R32G32B32A32_SFLOAT";
    case VK_FORMAT_D16_UNORM:
        return "D16_UNORM";
    case VK_FORMAT_X8_D24_UNORM_PACK32:
        return "X8_D24_UNORM_PACK32";
    case VK_FORMAT_D32_SFLOAT:
        return "D32_SFLOAT";
    case VK_FORMAT_D24_UNORM_S8_UINT:
        return "D24_UNORM_S8_UINT";
    case VK_FORMAT_D32_SFLOAT_S8_UINT:
        return "D32_SFLOAT_S8_UINT";
    case VK_FORMAT_BC1_RGBA_UNORM_BLOCK:
        return "BC1_RGBA_UNORM_BLOCK";
    case VK_FORMAT_BC1_RGBA_SRGB_BLOCK:
        return "BC1_RGBA_SRGB_BLOCK";
    case VK_FORMAT_BC2_UNORM_BLOCK:
        return "BC2_UNORM_BLOCK";
    case VK_FORMAT_BC2_SRGB_BLOCK:
        return "BC2_SRGB_BLOCK";
    case VK_FORMAT_BC3_UNORM_BLOCK:
        return "BC3_UNORM_BLOCK";
    case VK_FORMAT_BC3_SRGB_BLOCK:
        return "BC3_SRGB_BLOCK";
    case VK_FORMAT_BC4_UNORM_BLOCK:
        return "BC4_UNORM_BLOCK";
    case VK_FORMAT_BC5_UNORM_BLOCK:
        return "BC5_UNORM_BLOCK";
    default:
        return "other";
    }
}

}
