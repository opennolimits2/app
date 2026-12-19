#include "engine/vulkan/vulkan_memory_allocator.hpp"

#include "engine/log_function.hpp"
#include "engine/vulkan/vulkan_instance.hpp"
#include "engine/vulkan/vulkan_physical_device.hpp"
#include "engine/vulkan/vulkan_result.hpp"

#include <utility>

namespace engine::vulkan {

std::optional<VulkanMemoryAllocator> VulkanMemoryAllocator::create(VkInstance instance, VulkanPhysicalDevice const& physical_device, VkDevice device) {
    VmaAllocatorCreateInfo description = {
        .physicalDevice = physical_device.handle,
        .device = device,
        .instance = instance,
        .vulkanApiVersion = VulkanInstance::REQUIRED_API_VERSION,
    };
    VmaVulkanFunctions functions = {};
    if (!VulkanResult::succeeded(vmaImportVulkanFunctionsFromVolk(&description, &functions), "vmaImportVulkanFunctionsFromVolk")) {
        return std::nullopt;
    }
    description.pVulkanFunctions = &functions;
    VmaAllocator created = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vmaCreateAllocator(&description, &created), "vmaCreateAllocator")) {
        return std::nullopt;
    }
    leveled_log()(LogLevel::detail, "%s\n", "Vulkan memory allocator created");
    return VulkanMemoryAllocator(created);
}

bool VulkanMemoryAllocator::alive(VmaAllocator allocator) {
    return allocator != VK_NULL_HANDLE && live_allocator().load(std::memory_order_acquire) == allocator;
}

std::atomic<VmaAllocator>& VulkanMemoryAllocator::live_allocator() {
    static std::atomic<VmaAllocator> allocator = VK_NULL_HANDLE;
    return allocator;
}

VulkanMemoryAllocator::VulkanMemoryAllocator(VmaAllocator created) : allocator(created) {
    live_allocator().store(created, std::memory_order_release);
}

VulkanMemoryAllocator::VulkanMemoryAllocator(VulkanMemoryAllocator&& other) noexcept : allocator(std::exchange(other.allocator, {})) {}

VulkanMemoryAllocator& VulkanMemoryAllocator::operator=(VulkanMemoryAllocator&& other) noexcept {
    if (this != &other) {
        reset();
        allocator = std::exchange(other.allocator, {});
    }
    return *this;
}

VulkanMemoryAllocator::~VulkanMemoryAllocator() {
    reset();
}

void VulkanMemoryAllocator::reset() {
    if (allocator == VK_NULL_HANDLE) {
        return;
    }
    auto expected = allocator;
    live_allocator().compare_exchange_strong(expected, VK_NULL_HANDLE, std::memory_order_acq_rel);
    vmaDestroyAllocator(allocator);
    allocator = VK_NULL_HANDLE;
}

VmaAllocator VulkanMemoryAllocator::get() const {
    return allocator;
}

}
