#pragma once

#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_buffer.hpp"

#include <vk_mem_alloc.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace engine::vulkan {

struct VulkanStagingPool {
    static constexpr VkDeviceSize CHUNK_BYTES = 0x1000000;
    static constexpr VkDeviceSize OFFSET_ALIGNMENT = 0x100;
    static constexpr std::size_t RETAINED_CHUNK_COUNT = 4;

    struct Allocation {
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceSize offset = 0;
    };

    void initialize(VmaAllocator owning_allocator);
    void shutdown();
    std::optional<Allocation> stage(std::span<std::byte const> data, std::uint64_t pending_value, std::uint64_t completed_value);
    VkDeviceSize total_bytes() const;

private:
    struct Chunk {
        VulkanBuffer buffer;
        VkDeviceSize used = 0;
        std::uint64_t last_use = 0;
    };

    Chunk* reserve(VkDeviceSize size, std::uint64_t completed_value);
    void release_idle_chunks(std::uint64_t completed_value);

    VmaAllocator allocator = VK_NULL_HANDLE;
    std::vector<Chunk> chunks;
};

}
