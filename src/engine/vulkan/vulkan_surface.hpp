#pragma once

#include "engine/vulkan/vulkan.hpp"

namespace engine::vulkan {

struct VulkanSurface {
    VulkanSurface() = default;
    VulkanSurface(VkInstance owning_instance, VkSurfaceKHR owned_surface);
    VulkanSurface(VulkanSurface&& other) noexcept;
    VulkanSurface& operator=(VulkanSurface&& other) noexcept;
    VulkanSurface(VulkanSurface const&) = delete;
    VulkanSurface& operator=(VulkanSurface const&) = delete;
    ~VulkanSurface();

    VkSurfaceKHR get() const;
    void reset();

private:
    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
};

}
