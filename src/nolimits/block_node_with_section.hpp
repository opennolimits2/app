#pragma once

#include "nolimits/block_system.hpp"

namespace nolimits {
struct BlockNode;

struct BlockNodeWithSection : BlockNode {
    using BlockNode::BlockNode;
};
}
