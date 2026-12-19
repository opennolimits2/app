#pragma once

#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_device.hpp"

#include <utility>

namespace engine::vulkan {

template <typename Handle>
struct VulkanDeviceObject {
    using Destroy = void(VKAPI_PTR*)(VkDevice, Handle, VkAllocationCallbacks const*);

    VulkanDeviceObject() = default;

    VulkanDeviceObject(VkDevice owning_device, Handle owned_handle, Destroy destroy_function)
        : device(owning_device), handle(owned_handle), destroy(destroy_function) {}

    VulkanDeviceObject(VulkanDeviceObject&& other) noexcept
        : device(std::exchange(other.device, {})), handle(std::exchange(other.handle, {})),
          destroy(std::exchange(other.destroy, nullptr)) {}

    VulkanDeviceObject& operator=(VulkanDeviceObject&& other) noexcept {
        if (this != &other) {
            reset();
            device = std::exchange(other.device, {});
            handle = std::exchange(other.handle, {});
            destroy = std::exchange(other.destroy, nullptr);
        }
        return *this;
    }

    VulkanDeviceObject(VulkanDeviceObject const&) = delete;
    VulkanDeviceObject& operator=(VulkanDeviceObject const&) = delete;

    ~VulkanDeviceObject() {
        reset();
    }

    void reset() {
        if (handle != VK_NULL_HANDLE && VulkanDevice::alive(device)) {
            destroy(device, handle, nullptr);
        }
        device = VK_NULL_HANDLE;
        handle = VK_NULL_HANDLE;
        destroy = nullptr;
    }

    Handle get() const {
        return handle;
    }

private:
    VkDevice device = VK_NULL_HANDLE;
    Handle handle = VK_NULL_HANDLE;
    Destroy destroy = nullptr;
};

}
