#include "engine/vulkan/vulkan_frame.hpp"

#include "engine/vulkan/vulkan_renderer.hpp"
#include "engine/vulkan/vulkan_result.hpp"

namespace engine::vulkan {

std::optional<VulkanFrame> VulkanFrame::create(VkDevice device, std::uint32_t queue_family) {
    VulkanFrame frame;
    frame.device = device;
    VkCommandPoolCreateInfo const pool_description = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
        .queueFamilyIndex = queue_family,
    };
    VkCommandPool pool = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkCreateCommandPool(device, &pool_description, nullptr, &pool), "vkCreateCommandPool")) {
        return std::nullopt;
    }
    frame.command_pool = VulkanDeviceObject<VkCommandPool>(device, pool, vkDestroyCommandPool);
    VkSemaphoreCreateInfo const semaphore_description = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkSemaphore semaphore = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkCreateSemaphore(device, &semaphore_description, nullptr, &semaphore), "vkCreateSemaphore")) {
        return std::nullopt;
    }
    frame.image_available = VulkanDeviceObject<VkSemaphore>(device, semaphore, vkDestroySemaphore);
    return frame;
}

void VulkanFrame::forget_commands() {
    used_command_buffers = 0;
    upload_commands = VK_NULL_HANDLE;
    commands = VK_NULL_HANDLE;
}

bool VulkanFrame::begin_commands() {
    commands = begin_command_buffer();
    return commands != VK_NULL_HANDLE;
}

VkCommandBuffer VulkanFrame::begin_upload_commands() {
    if (upload_commands == VK_NULL_HANDLE) {
        upload_commands = begin_command_buffer();
    }
    return upload_commands;
}

std::uint32_t VulkanFrame::end_commands(std::array<VkCommandBufferSubmitInfo, 2>& submitted) {
    std::uint32_t count = 0;
    if (upload_commands != VK_NULL_HANDLE) {
        VkMemoryBarrier2 const barrier = {
            .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
            .srcStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
            .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
            .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
            .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
        };
        VkDependencyInfo const dependency = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &barrier};
        vkCmdPipelineBarrier2(upload_commands, &dependency);
    }
    for (auto* const recorded : {&upload_commands, &commands}) {
        if (*recorded == VK_NULL_HANDLE) {
            continue;
        }
        vkEndCommandBuffer(*recorded);
        submitted[count] = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO, .commandBuffer = *recorded};
        ++count;
        *recorded = VK_NULL_HANDLE;
    }
    return count;
}

VkCommandBuffer VulkanFrame::begin_command_buffer() {
    if (used_command_buffers == command_buffers.size()) {
        VulkanRenderer::instance()->command_stream.drain();
        VkCommandBufferAllocateInfo const allocation = {
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
            .commandPool = command_pool.get(),
            .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
            .commandBufferCount = 1,
        };
        VkCommandBuffer allocated = VK_NULL_HANDLE;
        if (!VulkanResult::succeeded(vkAllocateCommandBuffers(device, &allocation, &allocated), "vkAllocateCommandBuffers")) {
            return VK_NULL_HANDLE;
        }
        command_buffers.push_back(allocated);
    }
    auto* const recording = command_buffers[used_command_buffers];
    ++used_command_buffers;
    VkCommandBufferBeginInfo const begin = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };
    if (!VulkanResult::succeeded(vkBeginCommandBuffer(recording, &begin), "vkBeginCommandBuffer")) {
        return VK_NULL_HANDLE;
    }
    return recording;
}

}
