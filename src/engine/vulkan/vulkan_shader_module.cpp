#include "engine/vulkan/vulkan_shader_module.hpp"

#include "engine/log_function.hpp"
#include "engine/vulkan/vulkan_result.hpp"
#include "engine/vulkan/vulkan_spirv_compiler.hpp"

#include <string>

namespace engine::vulkan {

std::optional<VulkanDeviceObject<VkShaderModule>> VulkanShaderModule::create(VkDevice device, std::span<std::uint32_t const> words) {
    VkShaderModuleCreateInfo const description = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = words.size_bytes(),
        .pCode = words.data(),
    };
    VkShaderModule module = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkCreateShaderModule(device, &description, nullptr, &module), "vkCreateShaderModule")) {
        return std::nullopt;
    }
    return VulkanDeviceObject<VkShaderModule>(device, module, vkDestroyShaderModule);
}

std::optional<VulkanDeviceObject<VkShaderModule>> VulkanShaderModule::compile(VkDevice device, VkShaderStageFlagBits stage, std::string_view source) {
    std::string messages;
    auto const words = VulkanSpirvCompiler::compile(stage, source, messages);
    if (!words.has_value()) {
        log_error("Vulkan: shader compilation failed:\n%s\n", messages.c_str());
        return std::nullopt;
    }
    return create(device, *words);
}

}
