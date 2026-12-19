#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/shared_resource.hpp"
#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_device_object.hpp"
#include "engine/vulkan/vulkan_shader_compile_job.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

namespace engine::vulkan {

struct VulkanShaderProxy : SharedResource {
    static inline std::atomic<std::uint32_t> compiled_modules = 0;
    static inline std::atomic<std::uint32_t> failed_modules = 0;

    static std::shared_ptr<VulkanShaderProxy> obtain(VkShaderStageFlagBits stage, std::string const& source);

    VulkanShaderProxy(VkShaderStageFlagBits shader_stage, std::uint32_t shader_identifier);
    ~VulkanShaderProxy() override;

    void submit(std::string const& source);
    void join();
    VkShaderModule acquire();

    VkShaderStageFlagBits stage = VK_SHADER_STAGE_VERTEX_BIT;
    std::uint32_t identifier = 0;
    bool failed = false;

private:
    void finish(VulkanShaderCompileJob& finished_job);

    static inline std::atomic<std::uint32_t> next_identifier = 1;

    std::mutex mutex;
    IntrusivePointer<VulkanShaderCompileJob> job;
    VulkanDeviceObject<VkShaderModule> module;
};

}
