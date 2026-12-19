#pragma once

#include "engine/vulkan/vulkan.hpp"

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <thread>

namespace engine::vulkan {

struct VulkanCommandPoolResetter {
    VulkanCommandPoolResetter() = default;
    VulkanCommandPoolResetter(VulkanCommandPoolResetter const&) = delete;
    VulkanCommandPoolResetter& operator=(VulkanCommandPoolResetter const&) = delete;
    ~VulkanCommandPoolResetter();

    void start(VkDevice owning_device, VkSemaphore completion_timeline);
    void stop();
    void schedule(VkCommandPool pool, std::uint64_t completion_value);
    void wait_until_reset(VkCommandPool pool);

private:
    struct Job {
        VkCommandPool pool = VK_NULL_HANDLE;
        std::uint64_t completion_value = 0;
    };

    void run();
    bool pending(VkCommandPool pool) const;

    VkDevice device = VK_NULL_HANDLE;
    VkSemaphore timeline = VK_NULL_HANDLE;
    std::mutex mutex;
    std::condition_variable changed;
    std::deque<Job> jobs;
    VkCommandPool resetting = VK_NULL_HANDLE;
    bool stopping = false;
    std::thread worker;
};

}
