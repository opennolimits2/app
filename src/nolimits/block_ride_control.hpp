#pragma once

#include "nolimits/ride_control.hpp"

namespace nolimits {
struct BlockNode;

struct BlockRideControl : RideControl {
    BlockNode* node = nullptr;

    explicit BlockRideControl(BlockNode* new_node) : RideControl(RideControlCategory::block), node(new_node) {}
};
}
