#include "engine/vulkan/vulkan_swapchain.hpp"

#include "engine/log_function.hpp"
#include "engine/vulkan/vulkan_physical_device.hpp"
#include "engine/vulkan/vulkan_result.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>

namespace engine::vulkan {

std::optional<VulkanSwapchain> VulkanSwapchain::create(VulkanPhysicalDevice const& physical_device, VkDevice device, VkSurfaceKHR surface,
                                                       BackBufferSize const& size, bool vertical_sync, VkSwapchainKHR previous) {
    VkSurfaceCapabilitiesKHR capabilities = {};
    if (!VulkanResult::succeeded(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical_device.handle, surface, &capabilities),
                                 "vkGetPhysicalDeviceSurfaceCapabilitiesKHR")) {
        return std::nullopt;
    }
    auto const surface_format = choose_format(physical_device.handle, surface);
    if (!surface_format.has_value()) {
        return std::nullopt;
    }
    VulkanSwapchain created;
    created.format = surface_format->format;
    created.present_mode = choose_present_mode(physical_device.handle, surface, vertical_sync);
    if (capabilities.currentExtent.width != UINT32_MAX) {
        created.extent = capabilities.currentExtent;
    } else {
        created.extent = {
            .width = std::clamp(static_cast<std::uint32_t>(std::max(size.width, 1)), capabilities.minImageExtent.width, capabilities.maxImageExtent.width),
            .height =
                std::clamp(static_cast<std::uint32_t>(std::max(size.height, 1)), capabilities.minImageExtent.height, capabilities.maxImageExtent.height),
        };
    }
    if (created.extent.width == 0 || created.extent.height == 0) {
        return std::nullopt;
    }
    auto image_count = std::max(capabilities.minImageCount, 3u);
    if (capabilities.maxImageCount != 0) {
        image_count = std::min(image_count, capabilities.maxImageCount);
    }
    created.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                    (capabilities.supportedUsageFlags & (VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT));
    auto composite_alpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    for (auto const candidate : {VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR, VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
                                 VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR}) {
        if ((capabilities.supportedCompositeAlpha & candidate) != 0) {
            composite_alpha = candidate;
            break;
        }
    }
    VkSwapchainCreateInfoKHR const description = {
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = surface,
        .minImageCount = image_count,
        .imageFormat = surface_format->format,
        .imageColorSpace = surface_format->colorSpace,
        .imageExtent = created.extent,
        .imageArrayLayers = 1,
        .imageUsage = created.usage,
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .preTransform = capabilities.currentTransform,
        .compositeAlpha = composite_alpha,
        .presentMode = created.present_mode,
        .clipped = VK_TRUE,
        .oldSwapchain = previous,
    };
    VkSwapchainKHR handle = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkCreateSwapchainKHR(device, &description, nullptr, &handle), "vkCreateSwapchainKHR")) {
        return std::nullopt;
    }
    created.swapchain = VulkanDeviceObject<VkSwapchainKHR>(device, handle, vkDestroySwapchainKHR);
    std::uint32_t count = 0;
    vkGetSwapchainImagesKHR(device, handle, &count, nullptr);
    std::vector<VkImage> images(count);
    vkGetSwapchainImagesKHR(device, handle, &count, images.data());
    created.images.reserve(count);
    for (auto* const image : images) {
        VkImageViewCreateInfo const view_description = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = image,
            .viewType = VK_IMAGE_VIEW_TYPE_2D,
            .format = created.format,
            .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1},
        };
        VkImageView view = VK_NULL_HANDLE;
        if (!VulkanResult::succeeded(vkCreateImageView(device, &view_description, nullptr, &view), "vkCreateImageView")) {
            return std::nullopt;
        }
        VkSemaphoreCreateInfo const semaphore_description = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VkSemaphore semaphore = VK_NULL_HANDLE;
        if (!VulkanResult::succeeded(vkCreateSemaphore(device, &semaphore_description, nullptr, &semaphore), "vkCreateSemaphore")) {
            vkDestroyImageView(device, view, nullptr);
            return std::nullopt;
        }
        created.images.push_back({
            .image = image,
            .view = VulkanDeviceObject<VkImageView>(device, view, vkDestroyImageView),
            .render_finished = VulkanDeviceObject<VkSemaphore>(device, semaphore, vkDestroySemaphore),
        });
    }
    log_detail("Vulkan swapchain created: %ux%u, %u images, format %d, %s\n", created.extent.width, created.extent.height, count,
               static_cast<int>(created.format), present_mode_name(created.present_mode));
    return created;
}

std::optional<VkSurfaceFormatKHR> VulkanSwapchain::choose_format(VkPhysicalDevice physical_device, VkSurfaceKHR surface) {
    std::uint32_t count = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(physical_device, surface, &count, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(count);
    vkGetPhysicalDeviceSurfaceFormatsKHR(physical_device, surface, &count, formats.data());
    if (formats.empty()) {
        log_error("%s\n", "Vulkan: surface offers no formats");
        return std::nullopt;
    }
    for (auto const preferred : {VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM}) {
        auto const found = std::ranges::find_if(formats, [preferred](VkSurfaceFormatKHR const& format) {
            return format.format == preferred && format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
        });
        if (found != formats.end()) {
            return *found;
        }
    }
    log_warning("Vulkan: no 8 bit UNORM swapchain format, using format %d\n", static_cast<int>(formats.front().format));
    return formats.front();
}

VkPresentModeKHR VulkanSwapchain::choose_present_mode(VkPhysicalDevice physical_device, VkSurfaceKHR surface, bool vertical_sync) {
    if (vertical_sync) {
        return VK_PRESENT_MODE_FIFO_KHR;
    }
    std::uint32_t count = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(physical_device, surface, &count, nullptr);
    std::vector<VkPresentModeKHR> modes(count);
    vkGetPhysicalDeviceSurfacePresentModesKHR(physical_device, surface, &count, modes.data());
    for (auto const preferred : {VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_MAILBOX_KHR}) {
        if (std::ranges::find(modes, preferred) != modes.end()) {
            return preferred;
        }
    }
    return VK_PRESENT_MODE_FIFO_KHR;
}

char const* VulkanSwapchain::present_mode_name(VkPresentModeKHR mode) {
    switch (mode) {
    case VK_PRESENT_MODE_IMMEDIATE_KHR:
        return "immediate";
    case VK_PRESENT_MODE_MAILBOX_KHR:
        return "mailbox";
    case VK_PRESENT_MODE_FIFO_RELAXED_KHR:
        return "fifo relaxed";
    default:
        return "fifo";
    }
}

VkSwapchainKHR VulkanSwapchain::get() const {
    return swapchain.get();
}

}
