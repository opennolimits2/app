#pragma once

#include "nolimits/block_system.hpp"
#include "nolimits/shuttle_block_node.hpp"

namespace nolimits {
struct ShuttleStorageBlockNode : ShuttleBlockNode {
    using ShuttleBlockNode::ShuttleBlockNode;
    void reset_ranges(double first_train_length) override;
};
}
