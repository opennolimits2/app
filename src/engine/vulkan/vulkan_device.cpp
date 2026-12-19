#include "engine/vulkan/vulkan_device.hpp"

#include "engine/log_function.hpp"
#include "engine/vulkan/vulkan_physical_device.hpp"
#include "engine/vulkan/vulkan_result.hpp"

#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace engine::vulkan {

std::optional<VulkanDevice> VulkanDevice::create(VulkanPhysicalDevice const& physical_device) {
    std::array const priorities = {1.0f};
    VkDeviceQueueCreateInfo const queue_description = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = physical_device.graphics_queue_family,
        .queueCount = 1,
        .pQueuePriorities = priorities.data(),
    };
    std::vector<char const*> extensions = {VK_KHR_SWAPCHAIN_EXTENSION_NAME, VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME};
    if (physical_device.portability_subset) {
        extensions.push_back("VK_KHR_portability_subset");
    }
    VkPhysicalDeviceDepthClipControlFeaturesEXT depth_clip = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_CLIP_CONTROL_FEATURES_EXT,
        .depthClipControl = VK_TRUE,
    };
    if (physical_device.depth_clip_control) {
        extensions.push_back(VK_EXT_DEPTH_CLIP_CONTROL_EXTENSION_NAME);
    }
    auto const& supported = physical_device.features;
    VkPhysicalDeviceVulkan13Features vulkan13 = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
        .pNext = physical_device.depth_clip_control ? &depth_clip : nullptr,
        .synchronization2 = VK_TRUE,
        .dynamicRendering = VK_TRUE,
    };
    VkPhysicalDeviceVulkan12Features vulkan12 = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
        .pNext = &vulkan13,
        .hostQueryReset = VK_TRUE,
        .timelineSemaphore = VK_TRUE,
    };
    VkPhysicalDeviceFeatures2 const features = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
        .pNext = &vulkan12,
        .features =
            {
                .independentBlend = supported.independentBlend,
                .sampleRateShading = VK_TRUE,
                .depthClamp = supported.depthClamp,
                .depthBiasClamp = supported.depthBiasClamp,
                .fillModeNonSolid = supported.fillModeNonSolid,
                .samplerAnisotropy = supported.samplerAnisotropy,
                .textureCompressionBC = supported.textureCompressionBC,
                .occlusionQueryPrecise = VK_TRUE,
                .shaderClipDistance = supported.shaderClipDistance,
            },
    };
    VkDeviceCreateInfo const description = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = &features,
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &queue_description,
        .enabledExtensionCount = static_cast<std::uint32_t>(extensions.size()),
        .ppEnabledExtensionNames = extensions.data(),
    };
    VkDevice created = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkCreateDevice(physical_device.handle, &description, nullptr, &created), "vkCreateDevice")) {
        return std::nullopt;
    }
    volkLoadDevice(created);
    VkQueue queue = VK_NULL_HANDLE;
    vkGetDeviceQueue(created, physical_device.graphics_queue_family, 0, &queue);
    log_detail("Vulkan device created, queue family %u\n", physical_device.graphics_queue_family);
    return VulkanDevice(created, queue);
}

bool VulkanDevice::alive(VkDevice device) {
    return device != VK_NULL_HANDLE && live_device().load(std::memory_order_acquire) == device;
}

std::atomic<VkDevice>& VulkanDevice::live_device() {
    static std::atomic<VkDevice> device = VK_NULL_HANDLE;
    return device;
}

VulkanDevice::VulkanDevice(VkDevice created, VkQueue graphics) : device(created), queue(graphics) {
    live_device().store(created, std::memory_order_release);
}

VulkanDevice::VulkanDevice(VulkanDevice&& other) noexcept
    : device(std::exchange(other.device, {})), queue(std::exchange(other.queue, {})) {}

VulkanDevice& VulkanDevice::operator=(VulkanDevice&& other) noexcept {
    if (this != &other) {
        reset();
        device = std::exchange(other.device, {});
        queue = std::exchange(other.queue, {});
    }
    return *this;
}

VulkanDevice::~VulkanDevice() {
    reset();
}

void VulkanDevice::reset() {
    if (device == VK_NULL_HANDLE) {
        return;
    }
    vkDeviceWaitIdle(device);
    auto expected = device;
    live_device().compare_exchange_strong(expected, VK_NULL_HANDLE, std::memory_order_acq_rel);
    vkDestroyDevice(device, nullptr);
    device = VK_NULL_HANDLE;
    queue = VK_NULL_HANDLE;
}

VkDevice VulkanDevice::get() const {
    return device;
}

VkQueue VulkanDevice::graphics_queue() const {
    return queue;
}

void VulkanDevice::wait_idle() const {
    if (device != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(device);
    }
}

}
