#pragma once

#include "engine/vulkan/vulkan.hpp"

#include <optional>

namespace engine::vulkan {

struct VulkanPhysicalDevice;

struct VulkanDevice {
    static std::optional<VulkanDevice> create(VulkanPhysicalDevice const& physical_device);

    VulkanDevice() = default;
    VulkanDevice(VulkanDevice&& other) noexcept;
    VulkanDevice& operator=(VulkanDevice&& other) noexcept;
    VulkanDevice(VulkanDevice const&) = delete;
    VulkanDevice& operator=(VulkanDevice const&) = delete;
    ~VulkanDevice();

    VkDevice get() const;
    VkQueue graphics_queue() const;
    void wait_idle() const;

private:
    VulkanDevice(VkDevice created, VkQueue queue);
    void reset();

    VkDevice device = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
};

}
