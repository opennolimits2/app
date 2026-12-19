#include "engine/vulkan/vulkan_shader_compile_job.hpp"

#include "engine/vulkan/vulkan_shader_module.hpp"
#include "engine/vulkan/vulkan_spirv_compiler.hpp"

#include <utility>

namespace engine::vulkan {

VulkanShaderCompileJob::VulkanShaderCompileJob(VkDevice owning_device, VkShaderStageFlagBits shader_stage, std::string shader_source)
    : device(owning_device), stage(shader_stage), source(std::move(shader_source)) {}

void VulkanShaderCompileJob::run() {
    auto const words = VulkanSpirvCompiler::compile(stage, source, messages);
    if (!words.has_value()) {
        return;
    }
    auto created = VulkanShaderModule::create(device, *words);
    if (created.has_value()) {
        module = std::move(*created);
    }
}

}
