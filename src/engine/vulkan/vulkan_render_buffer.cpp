#include "engine/vulkan/vulkan_render_buffer.hpp"

#include "engine/gui/gui_types.hpp"
#include "engine/log_function.hpp"
#include "engine/vulkan/vulkan_renderer.hpp"
#include "engine/vulkan/vulkan_result.hpp"

#include <utility>

namespace engine::vulkan {

VulkanRenderBuffer::VulkanRenderBuffer(PixelFormat buffer_format, BitmapSize const* buffer_size, std::uint8_t buffer_msaa, VulkanFormatEntry const& entry)
    : RenderBuffer(buffer_format, buffer_size, buffer_msaa), format_entry(entry) {}

VulkanRenderBuffer::~VulkanRenderBuffer() {
    auto* const renderer = VulkanRenderer::instance();
    if (renderer == nullptr) {
        return;
    }
    if (image.get() != VK_NULL_HANDLE) {
        renderer->deletion_queue.retire(std::move(image));
    }
    if (view.get() != VK_NULL_HANDLE) {
        renderer->deletion_queue.retire(std::move(view));
    }
}

VulkanAttachment VulkanRenderBuffer::attachment() {
    return {.image = &image, .view = view.get(), .aspects = format_entry.aspects, .format = format_entry.format, .samples = samples};
}

std::shared_ptr<VulkanRenderBuffer> VulkanRenderBuffer::create(VulkanRenderer& renderer, PixelFormat format, bool srgb, gui::Size const* size,
                                                               std::uint8_t msaa) {
    if (!renderer.validate_render_buffer_parameters(format, srgb, size, msaa)) {
        return {};
    }
    auto source = format;
    auto color_srgb = false;
    switch (format) {
    case PixelFormat::bgr5x1:
    case PixelFormat::bgr5a1:
    case PixelFormat::rgbx8:
    case PixelFormat::rgba8:
        source = PixelFormat::rgba8;
        color_srgb = srgb;
        break;
    case PixelFormat::rgb10a2:
    case PixelFormat::rgba16_float:
    case PixelFormat::r32_float:
    case PixelFormat::rg32_float:
    case PixelFormat::rgba32_float:
    case PixelFormat::depth16:
    case PixelFormat::depth32_float:
        break;
    case PixelFormat::depth24:
    case PixelFormat::depth24_stencil8:
        source = PixelFormat::depth24_stencil8;
        break;
    default:
        log_error("Unsupported RenderBuffer format: %d\n", static_cast<int>(format));
        return {};
    }
    auto const& entry = renderer.format_table.entry(source, color_srgb);
    auto const depth = entry.depth_stencil();
    if (!entry.usable() || (depth ? !entry.depth_stencil_attachment() : !entry.color_attachment())) {
        log_error("Failed to create render buffer: format %d is not renderable\n", static_cast<int>(format));
        return {};
    }
    auto quality = msaa;
    auto const samples = renderer.multisample_count(&quality);
    VkImageCreateInfo const description = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = entry.format,
        .extent = {.width = static_cast<std::uint32_t>(size->width), .height = static_cast<std::uint32_t>(size->height), .depth = 1},
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = samples,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = (depth ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT : VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                 VK_IMAGE_USAGE_TRANSFER_DST_BIT | (!depth && samples == VK_SAMPLE_COUNT_1_BIT ? VkImageUsageFlags{VK_IMAGE_USAGE_SAMPLED_BIT} : VkImageUsageFlags{0}),
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    auto created_image = VulkanImage::create(renderer.allocator_handle(), description, false);
    if (!created_image.has_value()) {
        log_error("Failed to create %s buffer\n", depth ? "depth" : "render");
        return {};
    }
    VkImageViewCreateInfo const view_description = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = created_image->get(),
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = entry.format,
        .subresourceRange = {.aspectMask = entry.aspects, .levelCount = 1, .layerCount = 1},
    };
    VkImageView view_handle = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkCreateImageView(renderer.device_handle(), &view_description, nullptr, &view_handle), "vkCreateImageView")) {
        return {};
    }
    BitmapSize const buffer_size = {.width = size->width, .height = size->height};
    auto buffer = std::make_shared<VulkanRenderBuffer>(format, &buffer_size, quality, entry);
    buffer->image = std::move(*created_image);
    buffer->view = VulkanDeviceObject<VkImageView>(renderer.device_handle(), view_handle, vkDestroyImageView);
    buffer->samples = samples;
    return buffer;
}

}
