#include "engine/vulkan/vulkan_sampler_cache.hpp"

#include "engine/vulkan/vulkan_result.hpp"

#include <algorithm>
#include <functional>

namespace engine::vulkan {

std::size_t VulkanSamplerCache::Key::Hash::operator()(Key const& key) const {
    std::uint64_t hash = 0xcbf29ce484222325;
    auto const mix = [&hash](std::uint64_t value) {
        hash ^= value;
        hash *= 0x100000001b3;
    };
    auto const& parameters = key.parameters;
    mix(static_cast<std::uint64_t>(parameters.min_filter));
    mix(static_cast<std::uint64_t>(parameters.mag_filter));
    mix(static_cast<std::uint64_t>(parameters.mipmap_mode));
    for (auto const address_mode : parameters.address_modes) {
        mix(static_cast<std::uint64_t>(address_mode));
    }
    mix(std::hash<float>{}(parameters.anisotropy));
    mix((parameters.compare ? 1u : 0u) | (parameters.global_filtering ? 2u : 0u) | (parameters.base_level_only ? 4u : 0u));
    mix(std::hash<float>{}(key.lod_bias));
    return static_cast<std::size_t>(hash);
}

void VulkanSamplerCache::initialize(VkDevice owning_device, float anisotropy_limit, float lod_bias_limit) {
    std::scoped_lock const lock(mutex);
    device = owning_device;
    maximum_anisotropy = std::max(anisotropy_limit, 1.0f);
    maximum_lod_bias = lod_bias_limit;
}

void VulkanSamplerCache::shutdown() {
    std::scoped_lock const lock(mutex);
    samplers.clear();
    device = VK_NULL_HANDLE;
}

VkSampler VulkanSamplerCache::obtain(VulkanSamplerParameters const& parameters, std::int32_t filtering_level, float lod_bias) {
    auto resolved = parameters;
    auto bias = 0.0f;
    if (parameters.global_filtering) {
        if (filtering_level != UNSET_FILTERING_LEVEL) {
            resolved.min_filter = VK_FILTER_LINEAR;
            resolved.mag_filter = VK_FILTER_LINEAR;
            resolved.mipmap_mode = filtering_level == 0 ? VK_SAMPLER_MIPMAP_MODE_NEAREST : VK_SAMPLER_MIPMAP_MODE_LINEAR;
            resolved.anisotropy = filtering_level >= 2 ? std::min(static_cast<float>(filtering_level), maximum_anisotropy) : 1.0f;
            resolved.base_level_only = false;
        }
        if (resolved.min_filter == VK_FILTER_LINEAR) {
            bias = std::clamp(lod_bias, -maximum_lod_bias, maximum_lod_bias);
        }
    }
    resolved.anisotropy = std::min(resolved.anisotropy, maximum_anisotropy);
    std::scoped_lock const lock(mutex);
    Key const key = {.parameters = resolved, .lod_bias = bias};
    if (auto const found = samplers.find(key); found != samplers.end()) {
        return found->second.get();
    }
    VkSamplerCreateInfo const description = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = resolved.mag_filter,
        .minFilter = resolved.min_filter,
        .mipmapMode = resolved.mipmap_mode,
        .addressModeU = resolved.address_modes[0],
        .addressModeV = resolved.address_modes[1],
        .addressModeW = resolved.address_modes[2],
        .mipLodBias = bias,
        .anisotropyEnable = resolved.anisotropy > 1.0f ? VK_TRUE : VK_FALSE,
        .maxAnisotropy = resolved.anisotropy,
        .compareEnable = resolved.compare ? VK_TRUE : VK_FALSE,
        .compareOp = VK_COMPARE_OP_LESS_OR_EQUAL,
        .minLod = 0.0f,
        .maxLod = resolved.base_level_only ? 0.25f : VK_LOD_CLAMP_NONE,
        .borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK,
    };
    VkSampler created = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkCreateSampler(device, &description, nullptr, &created), "vkCreateSampler")) {
        return VK_NULL_HANDLE;
    }
    samplers.emplace(key, VulkanDeviceObject<VkSampler>(device, created, vkDestroySampler));
    return created;
}

}
