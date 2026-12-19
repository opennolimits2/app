#include "engine/vulkan/vulkan_command_pool_resetter.hpp"

#include "engine/vulkan/vulkan_result.hpp"

#include <algorithm>

namespace engine::vulkan {

VulkanCommandPoolResetter::~VulkanCommandPoolResetter() {
    stop();
}

void VulkanCommandPoolResetter::start(VkDevice owning_device, VkSemaphore completion_timeline) {
    stop();
    device = owning_device;
    timeline = completion_timeline;
    stopping = false;
    worker = std::thread([this] { run(); });
}

void VulkanCommandPoolResetter::stop() {
    {
        std::scoped_lock const lock(mutex);
        stopping = true;
    }
    changed.notify_all();
    if (worker.joinable()) {
        worker.join();
    }
    jobs.clear();
    resetting = VK_NULL_HANDLE;
}

void VulkanCommandPoolResetter::schedule(VkCommandPool pool, std::uint64_t completion_value) {
    {
        std::scoped_lock const lock(mutex);
        jobs.push_back({.pool = pool, .completion_value = completion_value});
    }
    changed.notify_all();
}

bool VulkanCommandPoolResetter::pending(VkCommandPool pool) const {
    return resetting == pool || std::ranges::any_of(jobs, [pool](Job const& job) { return job.pool == pool; });
}

void VulkanCommandPoolResetter::wait_until_reset(VkCommandPool pool) {
    std::unique_lock lock(mutex);
    changed.wait(lock, [this, pool] { return !pending(pool); });
}

void VulkanCommandPoolResetter::run() {
    std::unique_lock lock(mutex);
    while (true) {
        changed.wait(lock, [this] { return stopping || !jobs.empty(); });
        if (stopping) {
            return;
        }
        auto const job = jobs.front();
        jobs.pop_front();
        resetting = job.pool;
        lock.unlock();
        VkSemaphoreWaitInfo const wait = {
            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO,
            .semaphoreCount = 1,
            .pSemaphores = &timeline,
            .pValues = &job.completion_value,
        };
        if (VulkanResult::succeeded(vkWaitSemaphores(device, &wait, UINT64_MAX), "vkWaitSemaphores")) {
            vkResetCommandPool(device, job.pool, 0);
        }
        lock.lock();
        resetting = VK_NULL_HANDLE;
        changed.notify_all();
    }
}

}
