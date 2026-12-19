#include "engine/vulkan/vulkan_surface.hpp"

#include <utility>

namespace engine::vulkan {

VulkanSurface::VulkanSurface(VkInstance owning_instance, VkSurfaceKHR owned_surface) : instance(owning_instance), surface(owned_surface) {}

VulkanSurface::VulkanSurface(VulkanSurface&& other) noexcept
    : instance(std::exchange(other.instance, VK_NULL_HANDLE)), surface(std::exchange(other.surface, VK_NULL_HANDLE)) {}

VulkanSurface& VulkanSurface::operator=(VulkanSurface&& other) noexcept {
    if (this != &other) {
        reset();
        instance = std::exchange(other.instance, VK_NULL_HANDLE);
        surface = std::exchange(other.surface, VK_NULL_HANDLE);
    }
    return *this;
}

VulkanSurface::~VulkanSurface() {
    reset();
}

void VulkanSurface::reset() {
    if (surface != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(instance, surface, nullptr);
    }
    instance = VK_NULL_HANDLE;
    surface = VK_NULL_HANDLE;
}

VkSurfaceKHR VulkanSurface::get() const {
    return surface;
}

}
