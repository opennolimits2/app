#include "engine/vulkan/vulkan_default_frame_buffer.hpp"

#include "engine/log_function.hpp"
#include "engine/vulkan/vulkan_result.hpp"

#include <array>

namespace engine::vulkan {

VkImageAspectFlags VulkanDefaultFrameBuffer::depth_aspects(VkFormat format) {
    if (format == VK_FORMAT_D32_SFLOAT_S8_UINT || format == VK_FORMAT_D24_UNORM_S8_UINT) {
        return VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
    }
    return VK_IMAGE_ASPECT_DEPTH_BIT;
}

std::optional<VulkanDefaultFrameBuffer> VulkanDefaultFrameBuffer::create(VkDevice device, VmaAllocator allocator, VkExtent2D extent, VkFormat depth_format) {
    std::array const view_formats = {COLOR_FORMAT, RAW_COLOR_FORMAT};
    VkImageFormatListCreateInfo const format_list = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO,
        .viewFormatCount = static_cast<std::uint32_t>(view_formats.size()),
        .pViewFormats = view_formats.data(),
    };
    VkImageCreateInfo const description = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .pNext = &format_list,
        .flags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = COLOR_FORMAT,
        .extent = {.width = extent.width, .height = extent.height, .depth = 1},
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    auto image = VulkanImage::create(allocator, description, false);
    if (!image.has_value()) {
        return std::nullopt;
    }
    VulkanDefaultFrameBuffer created = {.color = std::move(*image), .extent = extent};
    auto const create_view = [&](VulkanImage const& source, VkFormat format, VkImageAspectFlags aspects) -> std::optional<VulkanDeviceObject<VkImageView>> {
        VkImageViewCreateInfo const view_description = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = source.get(),
            .viewType = VK_IMAGE_VIEW_TYPE_2D,
            .format = format,
            .subresourceRange = {.aspectMask = aspects, .levelCount = 1, .layerCount = 1},
        };
        VkImageView view = VK_NULL_HANDLE;
        if (!VulkanResult::succeeded(vkCreateImageView(device, &view_description, nullptr, &view), "vkCreateImageView")) {
            return std::nullopt;
        }
        return VulkanDeviceObject<VkImageView>(device, view, vkDestroyImageView);
    };
    auto color_view = create_view(created.color, COLOR_FORMAT, VK_IMAGE_ASPECT_COLOR_BIT);
    auto raw_color_view = create_view(created.color, RAW_COLOR_FORMAT, VK_IMAGE_ASPECT_COLOR_BIT);
    if (!color_view.has_value() || !raw_color_view.has_value()) {
        return std::nullopt;
    }
    created.color_view = std::move(*color_view);
    created.raw_color_view = std::move(*raw_color_view);
    if (depth_format != VK_FORMAT_UNDEFINED) {
        VkImageCreateInfo const depth_description = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
            .imageType = VK_IMAGE_TYPE_2D,
            .format = depth_format,
            .extent = {.width = extent.width, .height = extent.height, .depth = 1},
            .mipLevels = 1,
            .arrayLayers = 1,
            .samples = VK_SAMPLE_COUNT_1_BIT,
            .tiling = VK_IMAGE_TILING_OPTIMAL,
            .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        };
        auto depth_image = VulkanImage::create(allocator, depth_description, false);
        if (!depth_image.has_value()) {
            return std::nullopt;
        }
        created.depth = std::move(*depth_image);
        auto view = create_view(created.depth, depth_format, depth_aspects(depth_format));
        if (!view.has_value()) {
            return std::nullopt;
        }
        created.depth_view = std::move(*view);
    }
    log_detail("Vulkan window image created: %ux%u%s\n", extent.width, extent.height, depth_format != VK_FORMAT_UNDEFINED ? " with depth" : "");
    return created;
}

void VulkanDefaultFrameBuffer::clear(VkCommandBuffer commands, VkClearColorValue const& clear_color) {
    color.transition(commands, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT);
    VkImageSubresourceRange const range = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1};
    vkCmdClearColorImage(commands, color.get(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &clear_color, 1, &range);
}

VulkanAttachment VulkanDefaultFrameBuffer::color_attachment() {
    return {.image = &color, .view = color_view.get(), .aspects = VK_IMAGE_ASPECT_COLOR_BIT, .format = COLOR_FORMAT, .samples = VK_SAMPLE_COUNT_1_BIT};
}

VulkanAttachment VulkanDefaultFrameBuffer::depth_attachment() {
    if (depth.get() == VK_NULL_HANDLE) {
        return {};
    }
    return {.image = &depth, .view = depth_view.get(), .aspects = depth_aspects(depth.format), .format = depth.format, .samples = VK_SAMPLE_COUNT_1_BIT};
}

}
