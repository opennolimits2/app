#pragma once

#include "engine/background_job.hpp"
#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_input_layout.hpp"
#include "engine/vulkan/vulkan_pipeline_key.hpp"
#include "engine/vulkan/vulkan_shader_proxy.hpp"

#include <cstdint>
#include <memory>

namespace engine::vulkan {

struct VulkanPipelineCache;

struct VulkanPipelineCompileJob : BackgroundJob {
    VulkanPipelineCache const& cache;
    VulkanPipelineKey key;
    std::shared_ptr<VulkanShaderProxy> vertex_proxy;
    std::shared_ptr<VulkanShaderProxy> fragment_proxy;
    VulkanInputLayout input_layout;
    std::uint32_t shader_attributes = 0;
    VkPipeline pipeline = VK_NULL_HANDLE;

    VulkanPipelineCompileJob(VulkanPipelineCache const& owning_cache, VulkanPipelineKey const& pipeline_key, std::shared_ptr<VulkanShaderProxy> vertex,
                             std::shared_ptr<VulkanShaderProxy> fragment, VulkanInputLayout const& layout, std::uint32_t attributes);
    void run() override;
};

}
