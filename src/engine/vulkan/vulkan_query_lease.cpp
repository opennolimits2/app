#include "engine/vulkan/vulkan_query_lease.hpp"

#include "engine/vulkan/vulkan_query_pool.hpp"

#include <utility>

namespace engine::vulkan {

VulkanQueryLease::VulkanQueryLease(VulkanQueryPool* owning_pool, std::uint32_t first_slot) : pool(owning_pool), first(first_slot) {}

VulkanQueryLease::VulkanQueryLease(VulkanQueryLease&& other) noexcept : pool(std::exchange(other.pool, nullptr)), first(other.first) {}

VulkanQueryLease::~VulkanQueryLease() {
    if (pool != nullptr) {
        pool->release(first);
    }
}

}
