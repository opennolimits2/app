#pragma once

#include "engine/vulkan/vulkan.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace engine::vulkan {

struct VulkanInstance;
struct VulkanPlatform;

struct VulkanPhysicalDevice {
    static std::optional<VulkanPhysicalDevice> select(VulkanInstance const& instance, VulkanPlatform const& platform, std::string& reason);

    VkPhysicalDevice handle = VK_NULL_HANDLE;
    VkPhysicalDeviceProperties properties = {};
    VkPhysicalDeviceFeatures features = {};
    std::uint32_t graphics_queue_family = 0;
    bool portability_subset = false;
    bool depth_clip_control = false;
    std::string driver_name;
    std::string driver_info;

    std::string name() const;
    std::string api_version_text() const;
    bool is_software() const;
    void log_capabilities() const;

private:
    static std::optional<VulkanPhysicalDevice> evaluate(VulkanInstance const& instance, VkPhysicalDevice candidate, VulkanPlatform const& platform,
                                                        std::string& reason);
    static std::int32_t preference(VkPhysicalDeviceType type);
    static char const* type_name(VkPhysicalDeviceType type);
};

}
