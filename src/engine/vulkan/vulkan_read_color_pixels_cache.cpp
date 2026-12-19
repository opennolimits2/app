#include "engine/vulkan/vulkan_read_color_pixels_cache.hpp"

#include "engine/allege.hpp"
#include "engine/log_function.hpp"
#include "engine/vulkan/vulkan_attachment.hpp"
#include "engine/vulkan/vulkan_frame_buffer.hpp"
#include "engine/vulkan/vulkan_renderer.hpp"

#include <cstring>
#include <utility>

namespace engine::vulkan {

VulkanReadColorPixelsCache::VulkanReadColorPixelsCache() = default;

VulkanReadColorPixelsCache::~VulkanReadColorPixelsCache() {
    auto* const renderer = VulkanRenderer::instance();
    if (renderer != nullptr && readback.valid()) {
        renderer->deletion_queue.retire(std::move(readback));
    }
}

std::uint32_t VulkanReadColorPixelsCache::destination_bytes(PixelFormat format) {
    switch (format) {
    case PixelFormat::rgba8:
    case PixelFormat::bgra8:
    case PixelFormat::rgb10a2:
    case PixelFormat::r32_float:
        return 4;
    case PixelFormat::rgba16_float:
        return 8;
    default:
        return 0;
    }
}

bool VulkanReadColorPixelsCache::swaps_red_and_blue(VkFormat source, PixelFormat destination) {
    auto const source_bgra = source == VK_FORMAT_B8G8R8A8_UNORM || source == VK_FORMAT_B8G8R8A8_SRGB;
    auto const source_rgba = source == VK_FORMAT_R8G8B8A8_UNORM || source == VK_FORMAT_R8G8B8A8_SRGB;
    return (source_bgra && destination == PixelFormat::rgba8) || (source_rgba && destination == PixelFormat::bgra8);
}

bool VulkanReadColorPixelsCache::start_read(RendererContext*, FrameBuffer* frame_buffer, std::uint32_t attachment, ViewportRectangle const* viewport,
                                            PixelFormat format, bool asynchronous) {
    auto* const renderer = VulkanRenderer::instance();
    auto& context = renderer->context;
    start_read_result = StartReadResult::failure;
    auto const read_width = viewport->width;
    auto const read_height = viewport->height;
    if (read_width < 1 || read_height < 1 || attachment >= VulkanFrameBuffer::COLOR_ATTACHMENT_COUNT) {
        return false;
    }
    VulkanAttachment source;
    if (frame_buffer == nullptr) {
        if (attachment != 0 || renderer->default_frame_buffer() == nullptr) {
            return false;
        }
        source = renderer->default_frame_buffer()->color_attachment();
    } else {
        source = static_cast<VulkanFrameBuffer*>(frame_buffer)->colors[attachment];
    }
    if (!source.valid()) {
        log_warning("readColorPixels: no render target view for target %d\n", static_cast<int>(attachment));
        return false;
    }
    auto const pixel_bytes = destination_bytes(format);
    if (pixel_bytes == 0) {
        log_error("startReadColorPixels: unsupported image format\n");
        return false;
    }
    auto const source_bytes = VulkanFormatTable::texel_bytes(source.format);
    if (source_bytes != pixel_bytes) {
        log_warning("readColorPixels: unsupported dst format %d for source format %s\n", static_cast<int>(format),
                    VulkanFormatTable::format_name(source.format));
        return false;
    }
    auto& image = *source.image;
    if (viewport->x < 0 || viewport->y < 0 || viewport->x + read_width > static_cast<std::int32_t>(image.extent.width) ||
        viewport->y + read_height > static_cast<std::int32_t>(image.extent.height)) {
        log_error("readColorPixels: viewport out of range\n");
        return false;
    }
    auto const required = static_cast<VkDeviceSize>(read_width) * static_cast<VkDeviceSize>(read_height) * pixel_bytes;
    if (!readback.valid() || readback.size < required) {
        if (readback.valid()) {
            renderer->deletion_queue.retire(std::move(readback));
        }
        auto created = VulkanBuffer::create(renderer->allocator_handle(), required, VK_BUFFER_USAGE_TRANSFER_DST_BIT, VulkanBuffer::Access::host_read);
        if (!created.has_value() || created->data() == nullptr) {
            return false;
        }
        readback = std::move(*created);
    }
    context.finish_rendering();
    auto* const commands = renderer->current_commands();
    if (commands == VK_NULL_HANDLE) {
        return false;
    }
    auto* resolved = &image;
    VulkanImage resolve_target;
    if (image.samples != VK_SAMPLE_COUNT_1_BIT) {
        VkImageCreateInfo const description = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
            .imageType = VK_IMAGE_TYPE_2D,
            .format = image.format,
            .extent = image.extent,
            .mipLevels = 1,
            .arrayLayers = 1,
            .samples = VK_SAMPLE_COUNT_1_BIT,
            .tiling = VK_IMAGE_TILING_OPTIMAL,
            .usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        };
        auto created = VulkanImage::create(renderer->allocator_handle(), description, false);
        if (!created.has_value()) {
            return false;
        }
        resolve_target = std::move(*created);
        image.transition(commands, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT);
        resolve_target.transition(commands, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT);
        VkImageResolve const resolve = {
            .srcSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .layerCount = 1},
            .srcOffset = {.x = viewport->x, .y = viewport->y, .z = 0},
            .dstSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .layerCount = 1},
            .dstOffset = {.x = viewport->x, .y = viewport->y, .z = 0},
            .extent = {.width = static_cast<std::uint32_t>(read_width), .height = static_cast<std::uint32_t>(read_height), .depth = 1},
        };
        vkCmdResolveImage(commands, image.get(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, resolve_target.get(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1,
                          &resolve);
        resolved = &resolve_target;
    }
    resolved->transition(commands, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT);
    VkBufferImageCopy const region = {
        .bufferOffset = 0,
        .bufferRowLength = static_cast<std::uint32_t>(read_width),
        .bufferImageHeight = 0,
        .imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0, .baseArrayLayer = 0, .layerCount = 1},
        .imageOffset = {.x = viewport->x, .y = viewport->y, .z = 0},
        .imageExtent = {.width = static_cast<std::uint32_t>(read_width), .height = static_cast<std::uint32_t>(read_height), .depth = 1},
    };
    vkCmdCopyImageToBuffer(commands, resolved->get(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.get(), 1, &region);
    VkMemoryBarrier2 const barrier = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
        .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT,
        .dstAccessMask = VK_ACCESS_2_HOST_READ_BIT,
    };
    VkDependencyInfo const dependency = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &barrier};
    vkCmdPipelineBarrier2(commands, &dependency);
    if (resolve_target.get() != VK_NULL_HANDLE) {
        renderer->deletion_queue.retire(std::move(resolve_target));
    }
    source_format = source.format;
    destination_format = format;
    bytes_per_pixel = pixel_bytes;
    width = read_width;
    height = read_height;
    completion_value = renderer->pending_completion_value();
    start_read_result = asynchronous ? StartReadResult::pending : StartReadResult::finished;
    return true;
}

bool VulkanReadColorPixelsCache::is_read_complete() const {
    if (start_read_result == StartReadResult::failure) {
        return true;
    }
    return VulkanRenderer::instance()->is_complete(completion_value);
}

bool VulkanReadColorPixelsCache::finish_read(void const*, bool flip_vertically, void* destination) {
    ASSERT(start_read_result != StartReadResult::failure);
    auto* const renderer = VulkanRenderer::instance();
    if (!readback.valid() || destination == nullptr) {
        start_read_result = StartReadResult::failure;
        return destination == nullptr;
    }
    renderer->wait_for_completion(completion_value);
    readback.invalidate(0, VK_WHOLE_SIZE);
    auto const row_bytes = static_cast<std::size_t>(width) * bytes_per_pixel;
    auto const swap = swaps_red_and_blue(source_format, destination_format);
    auto const* const source = reinterpret_cast<std::uint8_t const*>(readback.data());
    auto* const target = static_cast<std::uint8_t*>(destination);
    for (std::int32_t row = 0; row < height; ++row) {
        auto const target_row = flip_vertically ? height - 1 - row : row;
        auto const* const source_row = source + static_cast<std::size_t>(row) * row_bytes;
        auto* const target_pixels = target + static_cast<std::size_t>(target_row) * row_bytes;
        if (!swap) {
            std::memcpy(target_pixels, source_row, row_bytes);
            continue;
        }
        for (std::int32_t column = 0; column < width; ++column) {
            auto const* const pixel = source_row + static_cast<std::size_t>(column) * 4;
            auto* const output = target_pixels + static_cast<std::size_t>(column) * 4;
            output[0] = pixel[2];
            output[1] = pixel[1];
            output[2] = pixel[0];
            output[3] = pixel[3];
        }
    }
    destination_format = PixelFormat::none;
    start_read_result = StartReadResult::failure;
    return true;
}

}
