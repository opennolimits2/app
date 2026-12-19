#pragma once

#include "engine/background_job.hpp"
#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_device_object.hpp"

#include <string>

namespace engine::vulkan {

struct VulkanShaderCompileJob : BackgroundJob {
    VkDevice device = VK_NULL_HANDLE;
    VkShaderStageFlagBits stage = VK_SHADER_STAGE_VERTEX_BIT;
    std::string source;
    VulkanDeviceObject<VkShaderModule> module;
    std::string messages;

    VulkanShaderCompileJob(VkDevice owning_device, VkShaderStageFlagBits shader_stage, std::string shader_source);
    void run() override;
};

}
