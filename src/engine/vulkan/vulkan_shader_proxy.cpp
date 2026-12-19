#include "engine/vulkan/vulkan_shader_proxy.hpp"

#include "engine/high_level_shader_description.hpp"
#include "engine/log_function.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/system.hpp"
#include "engine/vulkan/vulkan_renderer.hpp"

#include <utility>

namespace engine::vulkan {

std::shared_ptr<VulkanShaderProxy> VulkanShaderProxy::obtain(VkShaderStageFlagBits stage, std::string const& source) {
    SharedResourceKey key;
    build_shared_resource_key(key, stage == VK_SHADER_STAGE_VERTEX_BIT ? "VulkanShaderProxy<VS>" : "VulkanShaderProxy<FS>", source.size(), source.data());
    auto proxy = get_shared_resource_as<VulkanShaderProxy>(key);
    if (proxy != nullptr) {
        return proxy;
    }
    proxy = std::make_shared<VulkanShaderProxy>(stage, next_identifier.fetch_add(1));
    proxy->submit(source);
    register_shared_resource(key, proxy);
    return proxy;
}

VulkanShaderProxy::VulkanShaderProxy(VkShaderStageFlagBits shader_stage, std::uint32_t shader_identifier)
    : stage(shader_stage), identifier(shader_identifier) {}

VulkanShaderProxy::~VulkanShaderProxy() {
    join();
    auto* const renderer = VulkanRenderer::instance();
    if (renderer != nullptr && module.get() != VK_NULL_HANDLE) {
        renderer->deletion_queue.retire(std::move(module));
    }
}

void VulkanShaderProxy::submit(std::string const& source) {
    IntrusivePointer<VulkanShaderCompileJob> created(new VulkanShaderCompileJob(VulkanRenderer::instance()->device_handle(), stage, source));
    if (System::processor_information(ProcessorInformation::logical_processor_count) < 2) {
        created->run();
        std::scoped_lock const lock(mutex);
        finish(*created);
        return;
    }
    std::scoped_lock const lock(mutex);
    job = std::move(created);
    job->enqueue(BackgroundJobPriority::normal);
}

void VulkanShaderProxy::join() {
    std::scoped_lock const lock(mutex);
    if (job == nullptr) {
        return;
    }
    job->wait_until_finished();
    finish(*job);
    job.reset();
}

void VulkanShaderProxy::finish(VulkanShaderCompileJob& finished_job) {
    if (finished_job.module.get() == VK_NULL_HANDLE) {
        failed = true;
        ++failed_modules;
        log_error("Vulkan: %s shader compilation failed:\n%s\n", stage == VK_SHADER_STAGE_VERTEX_BIT ? "vertex" : "fragment", finished_job.messages.c_str());
        log_source_dump(finished_job.source);
        return;
    }
    ++compiled_modules;
    module = std::move(finished_job.module);
}

VkShaderModule VulkanShaderProxy::acquire() {
    join();
    return module.get();
}

}
