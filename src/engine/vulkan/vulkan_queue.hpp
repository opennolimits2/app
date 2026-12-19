#pragma once

#include "engine/vulkan/vulkan.hpp"

#include <mutex>

namespace engine::vulkan {

struct VulkanQueue {
    void configure(VkQueue queue_handle);
    VkResult submit(VkSubmitInfo2 const& submission, VkFence fence);
    VkResult present(VkPresentInfoKHR const& presentation);
    void wait_idle();

private:
    std::mutex mutex;
    VkQueue queue = VK_NULL_HANDLE;
};

}
