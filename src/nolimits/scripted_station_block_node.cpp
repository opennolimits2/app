#include "nolimits/scripted_station_block_node.hpp"

#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/scripted_block_node.hpp"
#include "nolimits/scripted_block_node_with_section.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"

namespace nolimits {
StationStateMachine const* ScriptedStationBlockNode::station() const {
    return &state_machine;
}

void ScriptedStationBlockNode::activate(BlockMode new_mode) {
    auto& node = *this;
    ScriptedBlockNode::activate(new_mode);
    state_machine.detect_flyer_cars();
    if (node.mode == BlockMode::full_manual) {
        node.state = BlockState::full_manual_mode;
        return;
    }
    auto const* entry = node.section->most_overlapping_train;
    if (entry != nullptr) {
        node.state = BlockState::station;
        state_machine.start_with_train(entry);
        return;
    }
    state_machine.reset_and_leave_synchronizer();
    node.state = BlockState::scripted;
}

void ScriptedStationBlockNode::set_mode(BlockMode new_mode) {
    auto& node = *this;
    auto const previous_mode = node.mode;
    node.mode = new_mode;
    if (new_mode == BlockMode::full_manual || previous_mode != BlockMode::full_manual) {
        return;
    }
    auto const* entry = node.section->most_overlapping_train;
    if (entry != nullptr) {
        node.state = BlockState::station;
        state_machine.start_with_train(entry);
        return;
    }
    state_machine.reset_and_leave_synchronizer();
    node.state = BlockState::scripted;
}

void ScriptedStationBlockNode::update(float time_step) {
    state_machine.update(time_step);
}

ScriptedStationBlockNode::ScriptedStationBlockNode(NLSection* new_section, CustomTrack const* new_custom_track,
                                                       NLSpecialTrack const* new_special_track, NLCoaster* new_coaster)
    : ScriptedBlockNodeWithSection(new_section, new_custom_track, new_special_track, new_coaster, true), state_machine(new_section) {
}
}
