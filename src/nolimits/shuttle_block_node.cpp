#include "nolimits/shuttle_block_node.hpp"

#include "nolimits/base_track.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/track_handle.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace nolimits {
void ShuttleBlockNode::extend_block(BlockNode*, BlockNode const*, BlockNode const*) {
}

void ShuttleBlockNode::propagate_block_extension() {
}

std::string const* ShuttleBlockNode::error_message() const {
    return &error_text;
}

void ShuttleBlockNode::reset_ranges(double) {
    ranges.clear();
    extendable_ranges.clear();
    end_position.track.base_track = nullptr;
    error_text.clear();
}
}
