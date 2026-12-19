#include "nolimits/scripted_switch_block_node.hpp"

#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/scripted_block_node.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"

namespace nolimits {
void ScriptedSwitchBlockNode::extend_block(BlockNode* target, BlockNode const* origin, BlockNode const* caller) {
    extend_switch_block(switch_track, target, origin, caller);
}

void ScriptedSwitchBlockNode::reset_ranges(double first_train_length) {
    reset_switch_ranges(switch_track, first_train_length);
}

ScriptedSwitchBlockNode::ScriptedSwitchBlockNode(SwitchTrackSpecialTrack* new_switch_track, NLCoaster* new_coaster)
    : ScriptedBlockNode(nullptr, nullptr, new_switch_track, new_coaster, false), switch_track(new_switch_track) {
}
}
