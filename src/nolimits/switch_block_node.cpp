#include "nolimits/switch_block_node.hpp"

#include "engine/allege.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/no_block_block_node.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/switch_track_special_track.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace nolimits {
void SwitchBlockNode::extend_block(BlockNode* target, BlockNode const* origin, BlockNode const* caller) {
    extend_switch_block(switch_track, target, origin, caller);
}

void SwitchBlockNode::reset_ranges(double first_train_length) {
    reset_switch_ranges(switch_track, first_train_length);
}

void SwitchBlockNode::detach_switch_trigger_point(engine::IntrusivePointer<TrackTriggerPoint>& point,
                                                    std::vector<SpecialTrackConnection> const& connections, std::size_t connection,
                                                    TrackTriggerListener& listener) {
    if (point == nullptr) {
        return;
    }
    ASSERT_VECTOR_INDEX(connection, connections.size());
    auto& connection_track = *connections[connection].track;
    connection_track.remove_track_point(connection_track.track_point_index(point.get()));
    point->trigger->erase_last_listener(&listener);
    point.reset();
}

SwitchBlockNode::SwitchBlockNode(SwitchTrackSpecialTrack* new_switch_track, NLCoaster* new_coaster)
    : NoBlockBlockNode(nullptr, nullptr, new_switch_track, new_coaster), switch_track(new_switch_track) {
}
}
