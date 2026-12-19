#pragma once

#include "engine/flags.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/no_block_block_node.hpp"
#include "nolimits/track_position.hpp"
#include "nolimits/track_range.hpp"
#include "nolimits/track_trigger_listener.hpp"
#include "nolimits/track_trigger_point.hpp"

#include <cstddef>
#include <vector>

namespace nolimits {
struct SpecialTrackConnection;
struct BlockNode;
struct SwitchTrackSpecialTrack;

struct SwitchBlockNode : NoBlockBlockNode {
    SwitchBlockNode(SwitchTrackSpecialTrack* new_switch_track, NLCoaster* new_coaster);
    void extend_block(BlockNode* target, BlockNode const* origin, BlockNode const* caller) override;
    void reset_ranges(double first_train_length) override;
    void detach_switch_trigger_point(engine::IntrusivePointer<TrackTriggerPoint>& point, std::vector<SpecialTrackConnection> const& connections,
                                     std::size_t connection, TrackTriggerListener& listener);

    SwitchTrackSpecialTrack* switch_track = nullptr;
};
}
