#pragma once

#include "engine/frame_buffer.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_device_object.hpp"
#include "engine/vulkan/vulkan_input_layout.hpp"
#include "engine/vulkan/vulkan_pipeline_compile_job.hpp"
#include "engine/vulkan/vulkan_pipeline_key.hpp"

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace engine {
struct JobState;
}

namespace engine::vulkan {

struct VulkanRenderProgram;

struct VulkanPipelineCache {
    static constexpr std::uint32_t UNIFORM_BINDING_COUNT = 4;
    static constexpr std::uint32_t TEXTURE_UNIT_COUNT = 16;

    struct RenderTargetUse {
        FrameBufferUsage usage = FrameBufferUsage::none;
        VulkanPipelineKey render_target;
        std::uint32_t frame_buffer_count = 0;
    };

    bool initialize(VkDevice owning_device, bool negative_one_to_one_depth);
    void shutdown();
    VkPipeline obtain(VulkanPipelineKey const& key, VkShaderModule vertex_module, VkShaderModule fragment_module, VulkanInputLayout const& input_layout,
                      std::uint32_t shader_attributes);
    VkPipeline create(VulkanPipelineKey const& key, VkShaderModule vertex_module, VkShaderModule fragment_module, VulkanInputLayout const& input_layout,
                      std::uint32_t shader_attributes) const;
    void prepare(FrameBufferUsage usage, VulkanRenderProgram const& program, VulkanInputLayout const& input_layout);
    void finish_prepared(JobState& job);
    void add_render_target(FrameBufferUsage usage, VulkanPipelineKey const& render_target);
    void remove_render_target(FrameBufferUsage usage, VulkanPipelineKey const& render_target);
    VkPipelineLayout layout() const;
    VkDescriptorSetLayout uniform_set_layout() const;
    std::size_t pipeline_count() const;

private:
    static VkPrimitiveTopology base_topology(VulkanTopologyClass topology_class);
    VkPipeline adopt(VulkanPipelineCompileJob& compile_job);

    VkDevice device = VK_NULL_HANDLE;
    bool depth_clip_control = false;
    VulkanDeviceObject<VkDescriptorSetLayout> uniform_layout;
    VulkanDeviceObject<VkDescriptorSetLayout> texture_layout;
    VulkanDeviceObject<VkPipelineLayout> pipeline_layout;
    VulkanDeviceObject<VkPipelineCache> cache;
    std::unordered_map<VulkanPipelineKey, VulkanDeviceObject<VkPipeline>, VulkanPipelineKey::Hash> pipelines;
    std::unordered_map<VulkanPipelineKey, IntrusivePointer<VulkanPipelineCompileJob>, VulkanPipelineKey::Hash> prepared;
    std::vector<RenderTargetUse> render_targets;
};

}
