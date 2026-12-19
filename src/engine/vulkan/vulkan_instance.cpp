#include "engine/vulkan/vulkan_instance.hpp"

#include "engine/log_function.hpp"
#include "engine/vulkan/vulkan_platform.hpp"
#include "engine/vulkan/vulkan_result.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

namespace engine::vulkan {

std::optional<VulkanInstance> VulkanInstance::create(VulkanPlatform const& platform) {
    auto const loader = platform.instance_procedure_loader();
    if (loader == nullptr) {
        log_error("%s\n", "Vulkan: no vkGetInstanceProcAddr available");
        return std::nullopt;
    }
    volkInitializeCustom(loader);
    auto const loader_version = volkGetInstanceVersion();
    log_detail("Vulkan instance version: %u.%u.%u\n", VK_API_VERSION_MAJOR(loader_version), VK_API_VERSION_MINOR(loader_version),
               VK_API_VERSION_PATCH(loader_version));
    if (loader_version < REQUIRED_API_VERSION) {
        log_error("%s\n", "Vulkan: instance version 1.3 or newer required");
        return std::nullopt;
    }
    std::uint32_t available_count = 0;
    if (!VulkanResult::succeeded(vkEnumerateInstanceExtensionProperties(nullptr, &available_count, nullptr), "vkEnumerateInstanceExtensionProperties")) {
        return std::nullopt;
    }
    std::vector<VkExtensionProperties> available(available_count);
    if (!VulkanResult::succeeded(vkEnumerateInstanceExtensionProperties(nullptr, &available_count, available.data()),
                                 "vkEnumerateInstanceExtensionProperties")) {
        return std::nullopt;
    }
    auto const is_available = [&available](char const* name) {
        return std::ranges::any_of(available, [name](VkExtensionProperties const& extension) { return std::strcmp(extension.extensionName, name) == 0; });
    };
    auto extensions = platform.required_instance_extensions();
    for (auto const* const extension : extensions) {
        if (!is_available(extension)) {
            log_error("Vulkan: required instance extension %s is missing\n", extension);
            return std::nullopt;
        }
    }
    VkInstanceCreateFlags flags = 0;
    if (is_available(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME)) {
        extensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
        flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
    }
    auto const layer_settings = is_available(VK_EXT_LAYER_SETTINGS_EXTENSION_NAME);
    if (layer_settings) {
        extensions.push_back(VK_EXT_LAYER_SETTINGS_EXTENSION_NAME);
    }
    VkBool32 const synchronous_queue_submits = VK_FALSE;
    VkBool32 const maximize_concurrent_compilation = VK_TRUE;
    std::array const layer_setting_values = {
        VkLayerSettingEXT{
            .pLayerName = "MoltenVK",
            .pSettingName = "MVK_CONFIG_SYNCHRONOUS_QUEUE_SUBMITS",
            .type = VK_LAYER_SETTING_TYPE_BOOL32_EXT,
            .valueCount = 1,
            .pValues = &synchronous_queue_submits,
        },
        VkLayerSettingEXT{
            .pLayerName = "MoltenVK",
            .pSettingName = "MVK_CONFIG_SHOULD_MAXIMIZE_CONCURRENT_COMPILATION",
            .type = VK_LAYER_SETTING_TYPE_BOOL32_EXT,
            .valueCount = 1,
            .pValues = &maximize_concurrent_compilation,
        },
    };
    VkLayerSettingsCreateInfoEXT const settings = {
        .sType = VK_STRUCTURE_TYPE_LAYER_SETTINGS_CREATE_INFO_EXT,
        .settingCount = static_cast<std::uint32_t>(layer_setting_values.size()),
        .pSettings = layer_setting_values.data(),
    };
    VkApplicationInfo const application = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .apiVersion = REQUIRED_API_VERSION,
    };
    VkInstanceCreateInfo const description = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pNext = layer_settings ? &settings : nullptr,
        .flags = flags,
        .pApplicationInfo = &application,
        .enabledExtensionCount = static_cast<std::uint32_t>(extensions.size()),
        .ppEnabledExtensionNames = extensions.data(),
    };
    VkInstance created = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkCreateInstance(&description, nullptr, &created), "vkCreateInstance")) {
        return std::nullopt;
    }
    volkLoadInstanceOnly(created);
    for (auto const* const extension : extensions) {
        log_detail("Vulkan instance extension: %s\n", extension);
    }
    leveled_log()(LogLevel::detail, "%s\n", "Vulkan instance created");
    return VulkanInstance(created);
}

VulkanInstance::VulkanInstance(VkInstance created) : instance(created) {}

VulkanInstance::VulkanInstance(VulkanInstance&& other) noexcept : instance(std::exchange(other.instance, {})) {}

VulkanInstance& VulkanInstance::operator=(VulkanInstance&& other) noexcept {
    if (this != &other) {
        reset();
        instance = std::exchange(other.instance, {});
    }
    return *this;
}

VulkanInstance::~VulkanInstance() {
    reset();
}

void VulkanInstance::reset() {
    if (instance == VK_NULL_HANDLE) {
        return;
    }
    vkDestroyInstance(instance, nullptr);
    instance = VK_NULL_HANDLE;
}

VkInstance VulkanInstance::get() const {
    return instance;
}

}
