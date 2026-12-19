#pragma once

#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_device_object.hpp"

#include <optional>

namespace engine::vulkan {

struct VulkanDefaultFrameBuffer;

struct VulkanPresentPass {
    static std::optional<VulkanPresentPass> create(VkDevice device);

    bool prepare(VkFormat target_format);
    void record(VkCommandBuffer commands, VulkanDefaultFrameBuffer& source, VkImage target, VkImageView target_view, VkExtent2D extent) const;

private:
    VkDevice device = VK_NULL_HANDLE;
    VulkanDeviceObject<VkShaderModule> vertex_shader;
    VulkanDeviceObject<VkShaderModule> fragment_shader;
    VulkanDeviceObject<VkSampler> sampler;
    VulkanDeviceObject<VkDescriptorSetLayout> descriptor_layout;
    VulkanDeviceObject<VkPipelineLayout> pipeline_layout;
    VulkanDeviceObject<VkPipeline> pipeline;
    VkFormat pipeline_format = VK_FORMAT_UNDEFINED;
};

}
