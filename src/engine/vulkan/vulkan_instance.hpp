#pragma once

#include "engine/vulkan/vulkan.hpp"

#include <cstdint>
#include <optional>

namespace engine::vulkan {

struct VulkanPlatform;

struct VulkanInstance {
    static constexpr std::uint32_t REQUIRED_API_VERSION = VK_API_VERSION_1_3;

    static std::optional<VulkanInstance> create(VulkanPlatform const& platform);

    VulkanInstance() = default;
    VulkanInstance(VulkanInstance&& other) noexcept;
    VulkanInstance& operator=(VulkanInstance&& other) noexcept;
    VulkanInstance(VulkanInstance const&) = delete;
    VulkanInstance& operator=(VulkanInstance const&) = delete;
    ~VulkanInstance();

    VkInstance get() const;

private:
    explicit VulkanInstance(VkInstance created);
    void reset();

    VkInstance instance = VK_NULL_HANDLE;
};

}
