#include "nolimits/merge_switch_block_node.hpp"

#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/switch_block_node.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/train.hpp"

#include <algorithm>
#include <vector>

namespace nolimits {
void MergeSwitchBlockNode::deactivate() {
    auto const& special_track = (*switch_track);
    detach_switch_trigger_point(first_entry_trigger_point, special_track.previous_connections, 0, *this);
    detach_switch_trigger_point(second_entry_trigger_point, switch_track->previous_connections, 1, *this);
    detach_switch_trigger_point(exit_trigger_point, switch_track->next_connections, 0, *this);
    mode = BlockMode::off;
}

void MergeSwitchBlockNode::update(float) {
}

void MergeSwitchBlockNode::set_mode(BlockMode new_mode) {
    auto& node = *this;
    auto const previous_mode = node.mode;
    node.mode = new_mode;
    if (new_mode == BlockMode::full_manual) {
        waiting_previous = nullptr;
        train = nullptr;
        reserved_previous = nullptr;
        node.state = BlockState::full_manual_mode;
        return;
    }
    if (previous_mode == BlockMode::full_manual || previous_mode == BlockMode::off) {
        waiting_previous = nullptr;
        train = nullptr;
        reserved_previous = nullptr;
        node.state = BlockState::idle;
    }
    if (new_mode != BlockMode::manual || node.state != BlockState::reserved) {
        return;
    }
    waiting_previous = nullptr;
    train = nullptr;
    reserved_previous = nullptr;
    node.state = BlockState::idle;
}

void MergeSwitchBlockNode::cancel_approach(BlockVisits& visits, BlockNode* caller) {
    auto& node = *this;
    if (node.state == BlockState::approaching_forward) {
        if (reserved_previous != caller) {
            return;
        }
        node.state = BlockState::idle;
        reserved_previous = nullptr;
        waiting_previous = nullptr;
        node.cancel_next_approaches(visits);
        return;
    }
    if (node.state != BlockState::reserved || reserved_previous != caller) {
        return;
    }
    node.state = BlockState::idle;
    reserved_previous = nullptr;
    waiting_previous = nullptr;
}

BlockNode* MergeSwitchBlockNode::find_next_block(BlockVisits& visits, BlockNode* origin) const {
    if (switch_track->state == -1) {
        return nullptr;
    }
    return BlockNode::find_next_block(visits, origin);
}
}
