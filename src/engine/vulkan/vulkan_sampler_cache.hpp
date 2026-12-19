#pragma once

#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_device_object.hpp"
#include "engine/vulkan/vulkan_sampler_parameters.hpp"

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <unordered_map>

namespace engine::vulkan {

struct VulkanSamplerCache {
    static constexpr std::int32_t UNSET_FILTERING_LEVEL = -1;

    void initialize(VkDevice owning_device, float maximum_anisotropy, float maximum_lod_bias);
    void shutdown();
    VkSampler obtain(VulkanSamplerParameters const& parameters, std::int32_t filtering_level, float lod_bias);

private:
    struct Key {
        struct Hash {
            std::size_t operator()(Key const& key) const;
        };

        VulkanSamplerParameters parameters;
        float lod_bias = 0.0f;

        bool operator==(Key const&) const = default;
    };

    std::mutex mutex;
    VkDevice device = VK_NULL_HANDLE;
    float maximum_anisotropy = 1.0f;
    float maximum_lod_bias = 0.0f;
    std::unordered_map<Key, VulkanDeviceObject<VkSampler>, Key::Hash> samplers;
};

}
