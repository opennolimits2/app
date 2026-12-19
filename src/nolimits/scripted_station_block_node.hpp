#pragma once

#include "nolimits/block_system.hpp"
#include "nolimits/scripted_block_node_with_section.hpp"
#include "nolimits/station.hpp"
#include "nolimits/track_position.hpp"
#include "nolimits/track_trigger.hpp"

namespace nolimits {
struct ScriptedStationBlockNode : ScriptedBlockNodeWithSection {
    ScriptedStationBlockNode(NLSection* new_section, CustomTrack const* new_custom_track, NLSpecialTrack const* new_special_track,
                               NLCoaster* new_coaster);
    void activate(BlockMode new_mode) override;
    void update(float time_step) override;
    void set_mode(BlockMode new_mode) override;
    StationStateMachine const* station() const override;

    StationStateMachine state_machine;
};
}
