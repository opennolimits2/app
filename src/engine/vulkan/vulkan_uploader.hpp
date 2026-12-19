#pragma once

#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_buffer.hpp"
#include "engine/vulkan/vulkan_device_object.hpp"
#include "engine/vulkan/vulkan_image.hpp"
#include "engine/vulkan/vulkan_queue.hpp"
#include "engine/vulkan/vulkan_staging_pool.hpp"

#include <vk_mem_alloc.h>

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <span>

namespace engine::vulkan {

struct VulkanRenderer;

struct VulkanUploader {
    static constexpr VkDeviceSize BATCH_BYTES = 0x4000000;
    static constexpr VkDeviceSize STAGING_LIMIT_BYTES = 0x20000000;

    bool initialize(VulkanRenderer& owning_renderer, VkDevice owning_device, VmaAllocator owning_allocator, VulkanQueue& owning_queue,
                    std::uint32_t queue_family);
    void shutdown();

    bool upload_to_buffer(VulkanBuffer& destination, VkDeviceSize offset, void const* data, VkDeviceSize size);
    bool read_from_buffer(VulkanBuffer const& source, VkDeviceSize offset, void* destination, VkDeviceSize size);
    bool upload_to_image(VulkanImage& image, VkImageAspectFlags aspects, VkImageLayout final_layout, std::span<std::byte const> data,
                         std::span<VkBufferImageCopy const> regions, bool generate_mip_chain);
    bool clear_image(VulkanImage& image, VkImageAspectFlags aspects, VkImageLayout final_layout);
    bool transition_image(VulkanImage& image, VkImageAspectFlags aspects, VkImageLayout final_layout);

private:
    std::optional<VulkanStagingPool::Allocation> stage(std::span<std::byte const> data);
    bool reserve_readback(VkDeviceSize size);
    bool submit_readback_and_wait();
    static void record_mip_chain(VkCommandBuffer commands, VulkanImage& image, VkImageAspectFlags aspects);

    std::mutex mutex;
    VulkanRenderer* renderer = nullptr;
    VkDevice device = VK_NULL_HANDLE;
    VmaAllocator allocator = VK_NULL_HANDLE;
    VulkanQueue* queue = nullptr;
    VulkanStagingPool staging;
    std::uint64_t batch_value = 0;
    VkDeviceSize batch_bytes = 0;
    VulkanDeviceObject<VkCommandPool> readback_pool;
    VkCommandBuffer readback_commands = VK_NULL_HANDLE;
    VulkanDeviceObject<VkFence> readback_fence;
    VulkanBuffer readback;
};

}
