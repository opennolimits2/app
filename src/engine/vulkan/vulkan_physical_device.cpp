#include "engine/vulkan/vulkan_physical_device.hpp"

#include "engine/log_function.hpp"
#include "engine/vulkan/vulkan_instance.hpp"
#include "engine/vulkan/vulkan_platform.hpp"
#include "engine/vulkan/vulkan_result.hpp"

#include <algorithm>
#include <cstring>
#include <utility>
#include <vector>

namespace engine::vulkan {

std::optional<VulkanPhysicalDevice> VulkanPhysicalDevice::select(VulkanInstance const& instance, VulkanPlatform const& platform, std::string& reason) {
    std::uint32_t count = 0;
    if (!VulkanResult::succeeded(vkEnumeratePhysicalDevices(instance.get(), &count, nullptr), "vkEnumeratePhysicalDevices")) {
        reason = "cannot enumerate devices";
        return std::nullopt;
    }
    std::vector<VkPhysicalDevice> candidates(count);
    if (!VulkanResult::succeeded(vkEnumeratePhysicalDevices(instance.get(), &count, candidates.data()), "vkEnumeratePhysicalDevices")) {
        reason = "cannot enumerate devices";
        return std::nullopt;
    }
    if (candidates.empty()) {
        reason = "no Vulkan device";
        return std::nullopt;
    }
    std::optional<VulkanPhysicalDevice> selected;
    for (auto* const candidate : candidates) {
        auto evaluated = evaluate(instance, candidate, platform, reason);
        if (!evaluated.has_value()) {
            continue;
        }
        if (!selected.has_value() || preference(evaluated->properties.deviceType) > preference(selected->properties.deviceType)) {
            selected = std::move(evaluated);
        }
    }
    if (!selected.has_value()) {
        return std::nullopt;
    }
    reason.clear();
    log_detail("Vulkan device selected: %s (%s, API %s)\n", selected->name().c_str(), type_name(selected->properties.deviceType),
               selected->api_version_text().c_str());
    return selected;
}

std::optional<VulkanPhysicalDevice> VulkanPhysicalDevice::evaluate(VulkanInstance const& instance, VkPhysicalDevice candidate, VulkanPlatform const& platform,
                                                                   std::string& reason) {
    VulkanPhysicalDevice device = {.handle = candidate};
    vkGetPhysicalDeviceProperties(candidate, &device.properties);
    VkPhysicalDeviceDriverProperties driver = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
    VkPhysicalDeviceProperties2 properties2 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &driver};
    if (device.properties.apiVersion >= VulkanInstance::REQUIRED_API_VERSION) {
        vkGetPhysicalDeviceProperties2(candidate, &properties2);
        device.driver_name = driver.driverName;
        device.driver_info = driver.driverInfo;
    }
    log_detail("Vulkan device found: %s (%s, API %s, vendor 0x%04x, driver 0x%08x)\n", device.name().c_str(), type_name(device.properties.deviceType),
               device.api_version_text().c_str(), device.properties.vendorID, device.properties.driverVersion);
    auto const rejected = [&reason](char const* text) {
        log_detail("  not usable: %s\n", text);
        reason = text;
        return std::nullopt;
    };
    if (device.properties.apiVersion < VulkanInstance::REQUIRED_API_VERSION) {
        return rejected("no device with Vulkan 1.3");
    }
    std::uint32_t extension_count = 0;
    vkEnumerateDeviceExtensionProperties(candidate, nullptr, &extension_count, nullptr);
    std::vector<VkExtensionProperties> extensions(extension_count);
    vkEnumerateDeviceExtensionProperties(candidate, nullptr, &extension_count, extensions.data());
    auto const has_extension = [&extensions](char const* name) {
        return std::ranges::any_of(extensions, [name](VkExtensionProperties const& extension) { return std::strcmp(extension.extensionName, name) == 0; });
    };
    if (!has_extension(VK_KHR_SWAPCHAIN_EXTENSION_NAME)) {
        return rejected("missing VK_KHR_swapchain");
    }
    if (!has_extension(VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME)) {
        return rejected("missing VK_KHR_push_descriptor");
    }
    device.portability_subset = has_extension("VK_KHR_portability_subset");
    VkPhysicalDeviceDepthClipControlFeaturesEXT depth_clip = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_CLIP_CONTROL_FEATURES_EXT};
    VkPhysicalDeviceVulkan13Features vulkan13 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .pNext = &depth_clip};
    VkPhysicalDeviceVulkan12Features vulkan12 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, .pNext = &vulkan13};
    VkPhysicalDeviceFeatures2 features = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &vulkan12};
    vkGetPhysicalDeviceFeatures2(candidate, &features);
    if (vulkan13.dynamicRendering == VK_FALSE || vulkan13.synchronization2 == VK_FALSE) {
        return rejected("missing dynamic rendering or synchronization2");
    }
    if (vulkan12.timelineSemaphore == VK_FALSE || vulkan12.hostQueryReset == VK_FALSE) {
        return rejected("missing timeline semaphores or host query reset");
    }
    if (features.features.sampleRateShading == VK_FALSE || features.features.occlusionQueryPrecise == VK_FALSE) {
        return rejected("missing sample rate shading or precise occlusion queries");
    }
    device.depth_clip_control = has_extension(VK_EXT_DEPTH_CLIP_CONTROL_EXTENSION_NAME) && depth_clip.depthClipControl != VK_FALSE;
    device.features = features.features;
    std::uint32_t family_count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(candidate, &family_count, nullptr);
    std::vector<VkQueueFamilyProperties> families(family_count);
    vkGetPhysicalDeviceQueueFamilyProperties(candidate, &family_count, families.data());
    for (std::uint32_t family = 0; family < family_count; ++family) {
        if ((families[family].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0 || !platform.supports_presentation(instance.get(), candidate, family)) {
            continue;
        }
        device.graphics_queue_family = family;
        return device;
    }
    return rejected("no graphics queue that can present");
}

void VulkanPhysicalDevice::log_capabilities() const {
    auto const& limits = properties.limits;
    log_detail("Vulkan driver version: 0x%08x, device id 0x%04x\n", properties.driverVersion, properties.deviceID);
    log_detail("Vulkan features: depth clip control %d, anisotropy %d, BC %d, independent blend %d, fill mode non solid %d, depth clamp %d\n",
               static_cast<int>(depth_clip_control), static_cast<int>(features.samplerAnisotropy), static_cast<int>(features.textureCompressionBC),
               static_cast<int>(features.independentBlend), static_cast<int>(features.fillModeNonSolid), static_cast<int>(features.depthClamp));
    log_detail("Vulkan limits: image 2D %u, cube %u, anisotropy %.1f, color attachments %u, uniform range %u, uniform alignment %u\n",
               limits.maxImageDimension2D, limits.maxImageDimensionCube, static_cast<double>(limits.maxSamplerAnisotropy), limits.maxColorAttachments,
               limits.maxUniformBufferRange, static_cast<std::uint32_t>(limits.minUniformBufferOffsetAlignment));
    log_detail("Vulkan sample counts: color 0x%x, depth 0x%x, timestamp period %.3f\n", limits.framebufferColorSampleCounts,
               limits.framebufferDepthSampleCounts, static_cast<double>(limits.timestampPeriod));
}

std::string VulkanPhysicalDevice::name() const {
    return properties.deviceName;
}

std::string VulkanPhysicalDevice::api_version_text() const {
    return std::to_string(VK_API_VERSION_MAJOR(properties.apiVersion)) + "." + std::to_string(VK_API_VERSION_MINOR(properties.apiVersion)) + "." +
           std::to_string(VK_API_VERSION_PATCH(properties.apiVersion));
}

bool VulkanPhysicalDevice::is_software() const {
    return properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU;
}

std::int32_t VulkanPhysicalDevice::preference(VkPhysicalDeviceType type) {
    switch (type) {
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
        return 3;
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
        return 2;
    case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
        return 1;
    default:
        return 0;
    }
}

char const* VulkanPhysicalDevice::type_name(VkPhysicalDeviceType type) {
    switch (type) {
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
        return "discrete";
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
        return "integrated";
    case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
        return "virtual";
    case VK_PHYSICAL_DEVICE_TYPE_CPU:
        return "cpu";
    default:
        return "other";
    }
}

}
