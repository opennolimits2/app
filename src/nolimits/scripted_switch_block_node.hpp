#pragma once

#include "nolimits/block_system.hpp"
#include "nolimits/scripted_block_node.hpp"
#include "nolimits/track_position.hpp"

namespace nolimits {
struct BlockNode;
struct SwitchTrackSpecialTrack;

struct ScriptedSwitchBlockNode : ScriptedBlockNode {
    ScriptedSwitchBlockNode(SwitchTrackSpecialTrack* new_switch_track, NLCoaster* new_coaster);
    void extend_block(BlockNode* target, BlockNode const* origin, BlockNode const* caller) override;
    void reset_ranges(double first_train_length) override;

    SwitchTrackSpecialTrack* switch_track = nullptr;
};
}
