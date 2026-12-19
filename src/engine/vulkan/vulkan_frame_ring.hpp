#pragma once

#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_buffer.hpp"
#include "engine/vulkan/vulkan_device_object.hpp"

#include <vk_mem_alloc.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace engine::vulkan {

struct VulkanFrameRing {
    static constexpr VkDeviceSize CHUNK_BYTES = 0x400000;
    static constexpr VkDeviceSize UNIFORM_RANGE = 0x4000;
    static constexpr VkDeviceSize ENVIRONMENT_RANGE_BYTES = 0x10000;
    static constexpr std::uint32_t DESCRIPTOR_SETS_PER_POOL = 64;

    struct Allocation {
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDescriptorSet descriptor_set = VK_NULL_HANDLE;
        VkDeviceSize offset = 0;
        std::byte* data = nullptr;
    };

    bool initialize(VkDevice owning_device, VmaAllocator owning_allocator, VkDescriptorSetLayout uniform_layout, std::size_t frame_count,
                    VkDeviceSize uniform_alignment, VkDeviceSize state_block_bytes, VkDeviceSize range_bytes);
    void shutdown();
    void begin_frame(std::size_t frame_slot);
    std::optional<Allocation> allocate(VkDeviceSize size);
    void flush_writes() const;
    VkDeviceSize maximum_allocation() const;
    std::uint64_t frame_serial() const;
    VkDeviceSize environment_range_bytes() const;

private:
    struct Chunk {
        VulkanBuffer buffer;
        VkDescriptorSet descriptor_set = VK_NULL_HANDLE;
    };

    struct Frame {
        std::vector<Chunk> chunks;
        std::size_t current = 0;
        VkDeviceSize used = 0;
    };

    bool add_chunk(Frame& frame);
    VkDescriptorSet create_descriptor_set(VkBuffer buffer);

    VkDevice device = VK_NULL_HANDLE;
    VmaAllocator allocator = VK_NULL_HANDLE;
    VkDescriptorSetLayout layout = VK_NULL_HANDLE;
    VkDeviceSize alignment = 16;
    VkDeviceSize state_range = 0;
    VkDeviceSize environment_range_size = 0;
    std::vector<Frame> frames;
    std::size_t frame_index = 0;
    std::uint64_t serial = 0;
    std::vector<VulkanDeviceObject<VkDescriptorPool>> pools;
    std::uint32_t sets_in_last_pool = 0;
};

}
