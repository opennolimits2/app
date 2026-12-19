#pragma once

#include <cstdint>

namespace engine::vulkan {

struct VulkanQueryPool;

struct VulkanQueryLease {
    VulkanQueryLease(VulkanQueryPool* owning_pool, std::uint32_t first_slot);
    VulkanQueryLease(VulkanQueryLease&& other) noexcept;
    VulkanQueryLease(VulkanQueryLease const&) = delete;
    VulkanQueryLease& operator=(VulkanQueryLease const&) = delete;
    VulkanQueryLease& operator=(VulkanQueryLease&&) = delete;
    ~VulkanQueryLease();

private:
    VulkanQueryPool* pool;
    std::uint32_t first;
};

}
