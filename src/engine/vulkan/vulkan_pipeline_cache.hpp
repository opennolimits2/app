#pragma once

#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_device_object.hpp"
#include "engine/vulkan/vulkan_input_layout.hpp"
#include "engine/vulkan/vulkan_pipeline_key.hpp"

#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace engine::vulkan {

struct VulkanPipelineCache {
    static constexpr std::uint32_t UNIFORM_BINDING_COUNT = 4;
    static constexpr std::uint32_t TEXTURE_UNIT_COUNT = 16;

    bool initialize(VkDevice owning_device, bool negative_one_to_one_depth);
    void shutdown();
    VkPipeline obtain(VulkanPipelineKey const& key, VkShaderModule vertex_module, VkShaderModule fragment_module, VulkanInputLayout const& input_layout,
                      std::uint32_t shader_attributes);
    VkPipelineLayout layout() const;
    VkDescriptorSetLayout uniform_set_layout() const;
    std::size_t pipeline_count() const;

private:
    VkPipeline create(VulkanPipelineKey const& key, VkShaderModule vertex_module, VkShaderModule fragment_module, VulkanInputLayout const& input_layout,
                      std::uint32_t shader_attributes);
    static VkPrimitiveTopology base_topology(VulkanTopologyClass topology_class);

    VkDevice device = VK_NULL_HANDLE;
    bool depth_clip_control = false;
    VulkanDeviceObject<VkDescriptorSetLayout> uniform_layout;
    VulkanDeviceObject<VkDescriptorSetLayout> texture_layout;
    VulkanDeviceObject<VkPipelineLayout> pipeline_layout;
    VulkanDeviceObject<VkPipelineCache> cache;
    std::unordered_map<VulkanPipelineKey, VulkanDeviceObject<VkPipeline>, VulkanPipelineKey::Hash> pipelines;
};

}
