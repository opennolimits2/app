#include "engine/vulkan/vulkan_queue.hpp"

namespace engine::vulkan {

void VulkanQueue::configure(VkQueue queue_handle) {
    std::scoped_lock const lock(mutex);
    queue = queue_handle;
}

VkResult VulkanQueue::submit(VkSubmitInfo2 const& submission, VkFence fence) {
    std::scoped_lock const lock(mutex);
    return vkQueueSubmit2(queue, 1, &submission, fence);
}

VkResult VulkanQueue::present(VkPresentInfoKHR const& presentation) {
    std::scoped_lock const lock(mutex);
    return vkQueuePresentKHR(queue, &presentation);
}

void VulkanQueue::wait_idle() {
    std::scoped_lock const lock(mutex);
    if (queue != VK_NULL_HANDLE) {
        vkQueueWaitIdle(queue);
    }
}

}
