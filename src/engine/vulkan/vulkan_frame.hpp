#pragma once

#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_device_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace engine::vulkan {

struct VulkanFrame {
    static std::optional<VulkanFrame> create(VkDevice device, std::uint32_t queue_family);

    void forget_commands();
    bool begin_commands();
    VkCommandBuffer begin_upload_commands();
    std::uint32_t end_commands(std::array<VkCommandBufferSubmitInfo, 2>& submitted);

    VkDevice device = VK_NULL_HANDLE;
    VulkanDeviceObject<VkCommandPool> command_pool;
    std::vector<VkCommandBuffer> command_buffers;
    std::size_t used_command_buffers = 0;
    VkCommandBuffer upload_commands = VK_NULL_HANDLE;
    VkCommandBuffer commands = VK_NULL_HANDLE;
    VulkanDeviceObject<VkSemaphore> image_available;
    std::uint64_t completion_value = 0;

private:
    VkCommandBuffer begin_command_buffer();
};

}
