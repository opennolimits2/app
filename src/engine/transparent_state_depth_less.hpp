#pragma once

#include "engine/transparent_queue.hpp"

namespace engine {
struct TransparentStateDepthLess {
    bool operator()(TransparentQueueItem const& left, TransparentQueueItem const& right) const {
        if (left.state_index < right.state_index) {
            return true;
        }
        if (left.state_index != right.state_index) {
            return false;
        }
        return left.depth < right.depth;
    }
};
}
