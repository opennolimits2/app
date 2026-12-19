#pragma once

#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_device_object.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace engine::vulkan {

struct VulkanShaderModule {
    static std::optional<VulkanDeviceObject<VkShaderModule>> create(VkDevice device, std::span<std::uint32_t const> words);
    static std::optional<VulkanDeviceObject<VkShaderModule>> compile(VkDevice device, VkShaderStageFlagBits stage, std::string_view source);
};

}
