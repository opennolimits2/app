#include "nolimits/switch_track_fork_special_track.hpp"

#include "engine/intrusive_pointer.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/fork_switch_block_node.hpp"
#include "nolimits/scripted_switch_block_node.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_trigger.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
void SwitchTrackForkSpecialTrack::apply_state() {
    auto& special_track = *this;
    update_branch_frames();
    special_track.disconnect_branch(0);
    special_track.disconnect_branch(1);
    auto const state = special_track.state;
    if (state == 1) {
        if (auto const previous = special_track.previous_connections[0].branch; previous != -1) {
            special_track.connect_branches(previous, 1);
        }
        if (auto const next = special_track.next_connections[1].branch; next != -1) {
            special_track.connect_branches(1, next);
        }
    } else if (state == 0) {
        if (auto const previous = special_track.previous_connections[0].branch; previous != -1) {
            special_track.connect_branches(previous, 0);
        }
        if (auto const next = special_track.next_connections[0].branch; next != -1) {
            special_track.connect_branches(0, next);
        }
    }
    special_track.finish_state_change();
}

SwitchTrackForkSpecialTrack::SwitchTrackForkSpecialTrack(char const* name) : SwitchTrackSpecialTrack(name) {}

bool SwitchTrackForkSpecialTrack::resize_connections(std::int32_t socket_count, std::int32_t plug_count) {
    auto const accepted = socket_count == 1 && plug_count == 2;
    if (accepted) {
        NLSpecialTrack::resize_connections(1, 2);
    }
    return accepted;
}

SwitchTrackForkSpecialTrack const* SwitchTrackForkSpecialTrack::as_fork_special_track() const {
    return this;
}

SpecialTrackType SwitchTrackForkSpecialTrack::special_track_type() const {
    return SpecialTrackType::switch_track_fork;
}

bool SwitchTrackForkSpecialTrack::is_exit_connection_track(Track const* track) const {
    return is_branch_track(first_connection_index, track) ||
           is_branch_track(second_connection_index, track);
}

bool SwitchTrackForkSpecialTrack::is_entry_connection_track(Track const* track) const {
    return is_branch_track(shared_connection_index, track);
}

void SwitchTrackForkSpecialTrack::refresh_for_style(CoasterStyle const* style) {
    rebuild_branches(style, false);
}

std::unique_ptr<BlockNode> SwitchTrackForkSpecialTrack::block_node(bool scripted) {
    auto* const coaster = owner_coaster;
    if (scripted) {
        return std::make_unique<ScriptedSwitchBlockNode>(this, coaster);
    }
    return std::make_unique<ForkSwitchBlockNode>(this, coaster);
}
}
