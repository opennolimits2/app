#include "nolimits/fork_switch_block_node.hpp"

#include "engine/allege.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/switch_block_node.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/train.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
std::int32_t ForkSwitchBlockNode::opposite_switch(std::int32_t state) {
    return state == -1 ? 0 : state ^ 1;
}

void ForkSwitchBlockNode::deactivate() {
    auto const& special_track = (*switch_track);
    detach_switch_trigger_point(entry_trigger_point, special_track.previous_connections, 0, *this);
    detach_switch_trigger_point(first_exit_trigger_point, switch_track->next_connections, 0, *this);
    detach_switch_trigger_point(second_exit_trigger_point, switch_track->next_connections, 1, *this);
    mode = BlockMode::off;
}

void ForkSwitchBlockNode::update(float) {
}

void ForkSwitchBlockNode::set_mode(BlockMode new_mode) {
    auto& node = *this;
    auto const previous_mode = node.mode;
    node.mode = new_mode;
    if (new_mode == BlockMode::full_manual) {
        train = nullptr;
        node.state = BlockState::full_manual_mode;
        return;
    }
    if (previous_mode == BlockMode::full_manual || previous_mode == BlockMode::off) {
        train = nullptr;
        node.state = BlockState::idle;
        preferred_switch = opposite_switch(switch_track->state);
        new_preferred_switch = -1;
        return;
    }
    if (new_mode != BlockMode::manual || node.state != BlockState::reserved) {
        return;
    }
    node.state = BlockState::idle;
    new_preferred_switch = -1;
}

void ForkSwitchBlockNode::cancel_approach(BlockVisits& visits, BlockNode*) {
    auto& node = *this;
    if (node.state == BlockState::approaching_forward) {
        train = nullptr;
        node.state = BlockState::idle;
        node.cancel_next_approaches(visits);
        return;
    }
    if (node.state != BlockState::reserved) {
        return;
    }
    train = nullptr;
    node.state = BlockState::idle;
    new_preferred_switch = -1;
}

BlockNode* ForkSwitchBlockNode::find_next_block(BlockVisits& visits, BlockNode* origin) const {
    auto const switch_state = switch_track->state;
    if (switch_state == -1) {
        return nullptr;
    }
    ASSERT_VECTOR_INDEX(static_cast<std::size_t>(switch_state), next_nodes.size());
    auto* next = next_nodes[switch_state];
    if (next == nullptr || next->has_block) {
        return next;
    }
    if (!visit_once(visits, next, 0)) {
        return nullptr;
    }
    return next->find_next_block(visits, origin);
}
}
