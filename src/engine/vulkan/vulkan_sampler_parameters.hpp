#pragma once

#include "engine/vulkan/vulkan.hpp"

#include <array>
#include <compare>

namespace engine::vulkan {

struct VulkanSamplerParameters {
    VkFilter min_filter = VK_FILTER_NEAREST;
    VkFilter mag_filter = VK_FILTER_NEAREST;
    VkSamplerMipmapMode mipmap_mode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    std::array<VkSamplerAddressMode, 3> address_modes = {
        VK_SAMPLER_ADDRESS_MODE_REPEAT,
        VK_SAMPLER_ADDRESS_MODE_REPEAT,
        VK_SAMPLER_ADDRESS_MODE_REPEAT,
    };
    float anisotropy = 1.0f;
    bool compare = false;
    bool global_filtering = false;
    bool base_level_only = false;

    auto operator<=>(VulkanSamplerParameters const&) const = default;
};

}
