#pragma once

#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_device_object.hpp"

#include <cstdint>
#include <mutex>
#include <optional>
#include <vector>

namespace engine::vulkan {

struct VulkanQueryPool {
    bool initialize(VkDevice owning_device, VkQueryType type, std::uint32_t group_count, std::uint32_t group_size);
    void shutdown();
    std::optional<std::uint32_t> acquire();
    void release(std::uint32_t first);
    void reset(std::uint32_t first) const;
    bool read(std::uint32_t first, std::uint64_t* values, bool* available) const;
    VkQueryPool get() const;
    bool valid() const;

private:
    mutable std::mutex mutex;
    VkDevice device = VK_NULL_HANDLE;
    VulkanDeviceObject<VkQueryPool> pool;
    std::uint32_t group_size = 1;
    std::vector<std::uint32_t> free_groups;
};

}
