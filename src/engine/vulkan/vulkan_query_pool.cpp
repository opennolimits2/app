#include "engine/vulkan/vulkan_query_pool.hpp"

#include "engine/vulkan/vulkan_result.hpp"

#include <array>

namespace engine::vulkan {

bool VulkanQueryPool::initialize(VkDevice owning_device, VkQueryType type, std::uint32_t group_count, std::uint32_t slots_per_group) {
    device = owning_device;
    group_size = slots_per_group;
    VkQueryPoolCreateInfo const description = {
        .sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
        .queryType = type,
        .queryCount = group_count * slots_per_group,
    };
    VkQueryPool created = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkCreateQueryPool(device, &description, nullptr, &created), "vkCreateQueryPool")) {
        return false;
    }
    pool = VulkanDeviceObject<VkQueryPool>(device, created, vkDestroyQueryPool);
    free_groups.clear();
    for (std::uint32_t group = group_count; group != 0; --group) {
        free_groups.push_back((group - 1) * slots_per_group);
    }
    return true;
}

void VulkanQueryPool::shutdown() {
    std::scoped_lock const lock(mutex);
    free_groups.clear();
    pool.reset();
    device = VK_NULL_HANDLE;
}

std::optional<std::uint32_t> VulkanQueryPool::acquire() {
    std::scoped_lock const lock(mutex);
    if (free_groups.empty()) {
        return std::nullopt;
    }
    auto const first = free_groups.back();
    free_groups.pop_back();
    return first;
}

void VulkanQueryPool::release(std::uint32_t first) {
    std::scoped_lock const lock(mutex);
    free_groups.push_back(first);
}

void VulkanQueryPool::reset(std::uint32_t first) const {
    vkResetQueryPool(device, pool.get(), first, group_size);
}

bool VulkanQueryPool::read(std::uint32_t first, std::uint64_t* values, bool* available) const {
    std::array<std::uint64_t, 8> data = {};
    auto const result = vkGetQueryPoolResults(device, pool.get(), first, group_size, sizeof(std::uint64_t) * group_size * 2, data.data(),
                                              sizeof(std::uint64_t) * 2, VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WITH_AVAILABILITY_BIT);
    if (result != VK_SUCCESS && result != VK_NOT_READY) {
        VulkanResult::succeeded(result, "vkGetQueryPoolResults");
        return false;
    }
    *available = true;
    for (std::uint32_t slot = 0; slot < group_size; ++slot) {
        values[slot] = data[slot * 2];
        if (data[slot * 2 + 1] == 0) {
            *available = false;
        }
    }
    return true;
}

VkQueryPool VulkanQueryPool::get() const {
    return pool.get();
}

bool VulkanQueryPool::valid() const {
    return pool.get() != VK_NULL_HANDLE;
}

}
