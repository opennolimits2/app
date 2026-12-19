#pragma once

#include "engine/vulkan/vulkan_platform.hpp"

#include <cstdint>
#include <vector>

namespace engine::sdl {

struct SDLVulkanPlatform : vulkan::VulkanPlatform {
    SDLVulkanPlatform();
    SDLVulkanPlatform(SDLVulkanPlatform const&) = delete;
    SDLVulkanPlatform& operator=(SDLVulkanPlatform const&) = delete;
    ~SDLVulkanPlatform() override;

    bool loaded() const;
    PFN_vkGetInstanceProcAddr instance_procedure_loader() const override;
    std::vector<char const*> required_instance_extensions() const override;
    bool supports_presentation(VkInstance instance, VkPhysicalDevice device, std::uint32_t queue_family) const override;

private:
    bool library_loaded = false;
};

}
