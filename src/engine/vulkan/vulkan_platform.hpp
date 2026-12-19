#pragma once

#include "engine/vulkan/vulkan.hpp"

#include <cstdint>
#include <vector>

namespace engine::vulkan {

struct VulkanPlatform {
    virtual ~VulkanPlatform() = default;
    virtual PFN_vkGetInstanceProcAddr instance_procedure_loader() const = 0;
    virtual std::vector<char const*> required_instance_extensions() const = 0;
    virtual bool supports_presentation(VkInstance instance, VkPhysicalDevice device, std::uint32_t queue_family) const = 0;
};

}
