#include "engine/vulkan/vulkan_deletion_queue.hpp"

namespace engine::vulkan {

void VulkanDeletionQueue::seal(std::uint64_t completion_value) {
    std::scoped_lock const lock(mutex);
    if (pending.empty()) {
        return;
    }
    sealed.push_back({.completion_value = completion_value, .objects = std::move(pending)});
    pending.clear();
}

void VulkanDeletionQueue::drain(std::uint64_t completed_value) {
    std::vector<Entry> released;
    {
        std::scoped_lock const lock(mutex);
        while (!sealed.empty() && sealed.front().completion_value <= completed_value) {
            released.push_back(std::move(sealed.front()));
            sealed.pop_front();
        }
    }
    released.clear();
}

void VulkanDeletionQueue::open() {
    std::scoped_lock const lock(mutex);
    closed = false;
}

void VulkanDeletionQueue::close() {
    std::deque<Entry> released;
    std::vector<std::shared_ptr<void>> released_pending;
    {
        std::scoped_lock const lock(mutex);
        closed = true;
        released.swap(sealed);
        released_pending.swap(pending);
    }
    released.clear();
    released_pending.clear();
}

}
