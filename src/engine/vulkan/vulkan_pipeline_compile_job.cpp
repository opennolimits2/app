#include "engine/vulkan/vulkan_pipeline_compile_job.hpp"

#include "engine/vulkan/vulkan_pipeline_cache.hpp"

#include <utility>

namespace engine::vulkan {

VulkanPipelineCompileJob::VulkanPipelineCompileJob(VulkanPipelineCache const& owning_cache, VulkanPipelineKey const& pipeline_key,
                                                   std::shared_ptr<VulkanShaderProxy> vertex, std::shared_ptr<VulkanShaderProxy> fragment,
                                                   VulkanInputLayout const& layout, std::uint32_t attributes)
    : cache(owning_cache), key(pipeline_key), vertex_proxy(std::move(vertex)), fragment_proxy(std::move(fragment)), input_layout(layout),
      shader_attributes(attributes) {}

void VulkanPipelineCompileJob::run() {
    auto const vertex_module = vertex_proxy->acquire();
    auto const fragment_module = fragment_proxy->acquire();
    if (vertex_module == VK_NULL_HANDLE || fragment_module == VK_NULL_HANDLE) {
        return;
    }
    pipeline = cache.create(key, vertex_module, fragment_module, input_layout, shader_attributes);
}

}
