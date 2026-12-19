#include "nolimits/shuttle_storage_block_node.hpp"

#include "nolimits/base_track.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/section.hpp"
#include "nolimits/shuttle_block_node.hpp"
#include "nolimits/track_handle.hpp"

#include <algorithm>
#include <vector>

namespace nolimits {
void ShuttleStorageBlockNode::reset_ranges(double) {
    ranges.clear();
    extendable_ranges.clear();
    end_position.track.base_track = nullptr;
    error_text.clear();
    auto const& range = section->range;
    add_track_range(ranges, range);
    end_position.assign(range.range_end, range.track);
}
}
