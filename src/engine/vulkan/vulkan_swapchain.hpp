#pragma once

#include "engine/back_buffer_size.hpp"
#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_device_object.hpp"

#include <optional>
#include <vector>

namespace engine::vulkan {

struct VulkanPhysicalDevice;

struct VulkanSwapchain {
    struct Image {
        VkImage image = VK_NULL_HANDLE;
        VulkanDeviceObject<VkImageView> view;
        VulkanDeviceObject<VkSemaphore> render_finished;
    };

    static std::optional<VulkanSwapchain> create(VulkanPhysicalDevice const& physical_device, VkDevice device, VkSurfaceKHR surface,
                                                 BackBufferSize const& size, bool vertical_sync, VkSwapchainKHR previous);

    VkSwapchainKHR get() const;

    VkFormat format = VK_FORMAT_UNDEFINED;
    VkExtent2D extent = {};
    VkPresentModeKHR present_mode = VK_PRESENT_MODE_FIFO_KHR;
    VkImageUsageFlags usage = 0;
    std::vector<Image> images;

private:
    static std::optional<VkSurfaceFormatKHR> choose_format(VkPhysicalDevice physical_device, VkSurfaceKHR surface);
    static VkPresentModeKHR choose_present_mode(VkPhysicalDevice physical_device, VkSurfaceKHR surface, bool vertical_sync);
    static char const* present_mode_name(VkPresentModeKHR mode);

    VulkanDeviceObject<VkSwapchainKHR> swapchain;
};

}
