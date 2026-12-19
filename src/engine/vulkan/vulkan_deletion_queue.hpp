#pragma once

#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::vulkan {

struct VulkanDeletionQueue {
    template <typename Object>
    void retire(Object&& object) {
        std::shared_ptr<void> owned = std::make_shared<std::decay_t<Object>>(std::forward<Object>(object));
        std::scoped_lock const lock(mutex);
        pending.push_back(std::move(owned));
    }

    void seal(std::uint64_t completion_value);
    void drain(std::uint64_t completed_value);
    void drain_all();

private:
    struct Entry {
        std::uint64_t completion_value = 0;
        std::vector<std::shared_ptr<void>> objects;
    };

    std::mutex mutex;
    std::vector<std::shared_ptr<void>> pending;
    std::deque<Entry> sealed;
};

}
