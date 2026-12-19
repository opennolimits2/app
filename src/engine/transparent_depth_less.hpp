#pragma once

#include "engine/transparent_queue.hpp"

namespace engine {
struct TransparentDepthLess {
    bool operator()(TransparentQueueItem const& left, TransparentQueueItem const& right) const {
        return left.depth < right.depth;
    }
};
}
