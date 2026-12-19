#include "engine/vulkan/vulkan_uploader.hpp"

#include "engine/allege.hpp"
#include "engine/vulkan/vulkan_renderer.hpp"
#include "engine/vulkan/vulkan_result.hpp"

#include <algorithm>
#include <cstring>
#include <vector>

namespace engine::vulkan {

bool VulkanUploader::initialize(VulkanRenderer& owning_renderer, VkDevice owning_device, VmaAllocator owning_allocator, VulkanQueue& owning_queue,
                                std::uint32_t queue_family) {
    renderer = &owning_renderer;
    device = owning_device;
    allocator = owning_allocator;
    queue = &owning_queue;
    staging.initialize(allocator);
    batch_value = 0;
    batch_bytes = 0;
    VkCommandPoolCreateInfo const pool_description = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
        .queueFamilyIndex = queue_family,
    };
    VkCommandPool pool = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkCreateCommandPool(device, &pool_description, nullptr, &pool), "vkCreateCommandPool")) {
        return false;
    }
    readback_pool = VulkanDeviceObject<VkCommandPool>(device, pool, vkDestroyCommandPool);
    VkCommandBufferAllocateInfo const buffer_description = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = pool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1,
    };
    if (!VulkanResult::succeeded(vkAllocateCommandBuffers(device, &buffer_description, &readback_commands), "vkAllocateCommandBuffers")) {
        return false;
    }
    VkFenceCreateInfo const fence_description = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence created_fence = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkCreateFence(device, &fence_description, nullptr, &created_fence), "vkCreateFence")) {
        return false;
    }
    readback_fence = VulkanDeviceObject<VkFence>(device, created_fence, vkDestroyFence);
    return true;
}

void VulkanUploader::shutdown() {
    std::scoped_lock const lock(mutex);
    staging.shutdown();
    readback.reset();
    readback_fence.reset();
    readback_commands = VK_NULL_HANDLE;
    readback_pool.reset();
    queue = nullptr;
    renderer = nullptr;
}

std::optional<VulkanStagingPool::Allocation> VulkanUploader::stage(std::span<std::byte const> data) {
    if (batch_value == renderer->pending_completion_value() && batch_bytes >= BATCH_BYTES) {
        renderer->flush_commands();
        if (staging.total_bytes() > STAGING_LIMIT_BYTES) {
            renderer->wait_for_completion(renderer->pending_completion_value() - 1);
        }
    }
    auto const pending_value = renderer->pending_completion_value();
    if (batch_value != pending_value) {
        batch_value = pending_value;
        batch_bytes = 0;
    }
    auto allocation = staging.stage(data, pending_value, renderer->completed_value());
    if (allocation.has_value()) {
        batch_bytes += data.size();
    }
    return allocation;
}

bool VulkanUploader::reserve_readback(VkDeviceSize size) {
    if (readback.valid() && readback.size >= size) {
        return true;
    }
    auto const rounded = std::max<VkDeviceSize>(size, std::max<VkDeviceSize>(readback.size * 2, 0x10000));
    auto created = VulkanBuffer::create(allocator, rounded, VK_BUFFER_USAGE_TRANSFER_DST_BIT, VulkanBuffer::Access::host_read);
    if (!created.has_value() || created->data() == nullptr) {
        return false;
    }
    readback = std::move(*created);
    return true;
}

bool VulkanUploader::submit_readback_and_wait() {
    if (!VulkanResult::succeeded(vkEndCommandBuffer(readback_commands), "vkEndCommandBuffer")) {
        return false;
    }
    VkCommandBufferSubmitInfo const command_buffer = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO, .commandBuffer = readback_commands};
    VkSubmitInfo2 const submission = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .commandBufferInfoCount = 1,
        .pCommandBufferInfos = &command_buffer,
    };
    auto const fence_handle = readback_fence.get();
    renderer->command_stream.drain();
    if (!VulkanResult::succeeded(queue->submit(submission, fence_handle), "vkQueueSubmit2 (readback)")) {
        return false;
    }
    auto const waited = VulkanResult::succeeded(vkWaitForFences(device, 1, &fence_handle, VK_TRUE, UINT64_MAX), "vkWaitForFences");
    vkResetFences(device, 1, &fence_handle);
    return waited;
}

bool VulkanUploader::upload_to_buffer(VulkanBuffer& destination, VkDeviceSize offset, void const* data, VkDeviceSize size) {
    if (size == 0) {
        return true;
    }
    if (destination.data() != nullptr) {
        std::memcpy(destination.data() + offset, data, size);
        destination.flush(offset, size);
        return true;
    }
    std::scoped_lock const lock(mutex);
    auto const allocation = stage(std::span(static_cast<std::byte const*>(data), static_cast<std::size_t>(size)));
    if (!allocation.has_value()) {
        return false;
    }
    auto* const commands = renderer->upload_commands();
    if (commands == VK_NULL_HANDLE) {
        return false;
    }
    VkBufferCopy const region = {.srcOffset = allocation->offset, .dstOffset = offset, .size = size};
    vkCmdCopyBuffer(commands, allocation->buffer, destination.get(), 1, &region);
    return true;
}

bool VulkanUploader::read_from_buffer(VulkanBuffer const& source, VkDeviceSize offset, void* destination, VkDeviceSize size) {
    if (size == 0) {
        return true;
    }
    if (source.data() != nullptr) {
        source.invalidate(offset, size);
        std::memcpy(destination, source.data() + offset, size);
        return true;
    }
    std::scoped_lock const lock(mutex);
    if (!reserve_readback(size)) {
        return false;
    }
    renderer->flush_commands();
    vkResetCommandBuffer(readback_commands, 0);
    VkCommandBufferBeginInfo const begin = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };
    if (!VulkanResult::succeeded(vkBeginCommandBuffer(readback_commands, &begin), "vkBeginCommandBuffer")) {
        return false;
    }
    VkMemoryBarrier2 const barrier = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
        .dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT,
    };
    VkDependencyInfo const dependency = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &barrier};
    vkCmdPipelineBarrier2(readback_commands, &dependency);
    VkBufferCopy const region = {.srcOffset = offset, .dstOffset = 0, .size = size};
    vkCmdCopyBuffer(readback_commands, source.get(), readback.get(), 1, &region);
    if (!submit_readback_and_wait()) {
        return false;
    }
    readback.invalidate(0, size);
    std::memcpy(destination, readback.data(), size);
    return true;
}

void VulkanUploader::record_mip_chain(VkCommandBuffer commands, VulkanImage& image, VkImageAspectFlags aspects) {
    if (image.level_count < 2) {
        return;
    }
    auto const level_barrier = [&](std::uint32_t level, VkImageLayout old_layout, VkImageLayout new_layout) {
        VkImageMemoryBarrier2 const barrier = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
            .srcStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
            .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
            .dstStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
            .dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT,
            .oldLayout = old_layout,
            .newLayout = new_layout,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = image.get(),
            .subresourceRange = {.aspectMask = aspects, .baseMipLevel = level, .levelCount = 1, .layerCount = image.layer_count},
        };
        VkDependencyInfo const dependency = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &barrier};
        vkCmdPipelineBarrier2(commands, &dependency);
    };
    auto const level_extent = [&](std::uint32_t level) {
        return VkOffset3D{
            .x = static_cast<std::int32_t>(std::max(image.extent.width >> level, 1u)),
            .y = static_cast<std::int32_t>(std::max(image.extent.height >> level, 1u)),
            .z = 1,
        };
    };
    for (std::uint32_t level = 1; level < image.level_count; ++level) {
        level_barrier(level - 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        VkImageBlit const blit = {
            .srcSubresource = {.aspectMask = aspects, .mipLevel = level - 1, .layerCount = image.layer_count},
            .srcOffsets = {VkOffset3D{}, level_extent(level - 1)},
            .dstSubresource = {.aspectMask = aspects, .mipLevel = level, .layerCount = image.layer_count},
            .dstOffsets = {VkOffset3D{}, level_extent(level)},
        };
        vkCmdBlitImage(commands, image.get(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, image.get(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit,
                       VK_FILTER_LINEAR);
    }
    level_barrier(image.level_count - 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    image.layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
}

bool VulkanUploader::upload_to_image(VulkanImage& image, VkImageAspectFlags aspects, VkImageLayout final_layout, std::span<std::byte const> data,
                                     std::span<VkBufferImageCopy const> regions, bool generate_mip_chain) {
    ASSERT(image.layout == VK_IMAGE_LAYOUT_UNDEFINED);
    std::scoped_lock const lock(mutex);
    auto const allocation = stage(data);
    if (!allocation.has_value()) {
        return false;
    }
    auto* const commands = renderer->upload_commands();
    if (commands == VK_NULL_HANDLE) {
        return false;
    }
    std::vector<VkBufferImageCopy> placed(regions.begin(), regions.end());
    for (auto& region : placed) {
        region.bufferOffset += allocation->offset;
    }
    image.copy_from_buffer(commands, allocation->buffer, aspects, placed);
    if (generate_mip_chain) {
        record_mip_chain(commands, image, aspects);
    }
    image.transition(commands, final_layout, aspects);
    return true;
}

bool VulkanUploader::clear_image(VulkanImage& image, VkImageAspectFlags aspects, VkImageLayout final_layout) {
    ASSERT(image.layout == VK_IMAGE_LAYOUT_UNDEFINED);
    std::scoped_lock const lock(mutex);
    auto* const commands = renderer->upload_commands();
    if (commands == VK_NULL_HANDLE) {
        return false;
    }
    image.transition(commands, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, aspects);
    VkImageSubresourceRange const range = {.aspectMask = aspects, .levelCount = VK_REMAINING_MIP_LEVELS, .layerCount = VK_REMAINING_ARRAY_LAYERS};
    if ((aspects & VK_IMAGE_ASPECT_COLOR_BIT) != 0) {
        VkClearColorValue const color = {};
        vkCmdClearColorImage(commands, image.get(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &color, 1, &range);
    } else {
        VkClearDepthStencilValue const depth = {.depth = 1.0f, .stencil = 0};
        vkCmdClearDepthStencilImage(commands, image.get(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &depth, 1, &range);
    }
    image.transition(commands, final_layout, aspects);
    return true;
}

bool VulkanUploader::transition_image(VulkanImage& image, VkImageAspectFlags aspects, VkImageLayout final_layout) {
    ASSERT(image.layout == VK_IMAGE_LAYOUT_UNDEFINED);
    std::scoped_lock const lock(mutex);
    auto* const commands = renderer->upload_commands();
    if (commands == VK_NULL_HANDLE) {
        return false;
    }
    image.transition(commands, final_layout, aspects);
    return true;
}

}
