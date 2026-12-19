#pragma once

#include "nolimits/block_system.hpp"
#include "nolimits/section_node_state.hpp"
#include "nolimits/track_trigger.hpp"

#include <array>
#include <string>

namespace nolimits {
struct BlockNode;

struct ShuttleBlockNode : BlockNode {
    using BlockNode::BlockNode;
    std::string const* error_message() const override;
    void extend_block(BlockNode* target, BlockNode const* origin, BlockNode const* caller) override;
    void reset_ranges(double first_train_length) override;
    void propagate_block_extension() override;

    std::string error_text;
};
}
