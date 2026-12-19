#include "nolimits/storage_block_node.hpp"

#include "engine/allege.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/lift_device.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/train.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace nolimits {
StorageBlockNode::~StorageBlockNode() {
    ASSERT(start_trigger_point == nullptr);

    ASSERT(end_trigger_point == nullptr);
}

void StorageBlockNode::activate(BlockMode new_mode) {
    train = nullptr;
    next_block_is_itself = false;
    previous_block_is_itself = false;
    ASSERT(start_trigger_point == nullptr);
    ASSERT(end_trigger_point == nullptr);
    start_trigger_point = build_trigger_point(false, this);
    end_trigger_point = build_trigger_point(true, this);
    mode = new_mode;
    set_mode(new_mode);
}

void StorageBlockNode::deactivate() {
    train = nullptr;
    detach_section_trigger_point(start_trigger_point, *this);
    detach_section_trigger_point(end_trigger_point, *this);
    mode = BlockMode::off;
}

void StorageBlockNode::set_mode(BlockMode new_mode) {
    mode = new_mode;
    if (new_mode == BlockMode::manual) {
        section->brake_command = BrakeCommand::open;
        section->transport_command = TransportCommand::off;
        section->fixed_speed_active = false;
        section->lift_command = LiftCommand::none;
        section->coupled_lift = nullptr;
        train = nullptr;
        next_block_is_itself = false;
        previous_block_is_itself = false;
        state = BlockState::offline;
        if (!section->settings.transport_enabled) {
            return;
        }
        auto const* most_overlapping_train = section->most_overlapping_train;
        if (most_overlapping_train == nullptr) {
            next_block_is_itself = false;
            state = BlockState::idle;
            return;
        }
        train = most_overlapping_train->train;
        state = BlockState::passing_forward_to_trigger;
        return;
    }
    if (new_mode == BlockMode::full_manual) {
        state = BlockState::full_manual_mode;
        section->brake_command = BrakeCommand::open;
        section->transport_command = TransportCommand::off;
        section->fixed_speed_active = false;
        section->lift_command = LiftCommand::none;
        section->coupled_lift = nullptr;
        next_block_is_itself = false;
        previous_block_is_itself = false;
        train = nullptr;
        return;
    }
    section->brake_command = BrakeCommand::open;
    section->transport_command = TransportCommand::off;
    section->fixed_speed_active = false;
    section->lift_command = LiftCommand::none;
    section->coupled_lift = nullptr;
    train = nullptr;
    next_block_is_itself = false;
    previous_block_is_itself = false;
    state = BlockState::offline;
}

bool StorageBlockNode::request_enter_from_previous(NLTrain* entering_train, BlockVisits& visits, BlockNode*, bool query_only) {
    ASSERT(entering_train != nullptr);
    if (mode != BlockMode::manual) {
        return false;
    }
    if (visits.front().node == this) {
        if (!query_only) {
            next_block_is_itself = true;
        }
        return true;
    }
    auto idle = state == BlockState::idle;
    if (!idle || query_only) {
        return idle;
    }
    next_block_is_itself = false;
    train = entering_train;
    state = BlockState::approaching_forward;
    return true;
}

bool StorageBlockNode::request_enter_from_next(NLTrain* entering_train, BlockVisits& visits, BlockNode*, bool query_only) {
    ASSERT(entering_train != nullptr);
    if (mode != BlockMode::manual) {
        return false;
    }
    if (visits.front().node == this) {
        if (!query_only) {
            previous_block_is_itself = true;
        }
        return true;
    }
    auto idle = state == BlockState::idle;
    if (!idle || query_only) {
        return idle;
    }
    previous_block_is_itself = false;
    train = entering_train;
    state = BlockState::approaching_backward;
    return true;
}

void StorageBlockNode::cancel_approach(BlockVisits&, BlockNode*) {
    if (state != BlockState::approaching_forward) {
        return;
    }
    train = nullptr;
    next_block_is_itself = false;
    previous_block_is_itself = false;
    state = mode == BlockMode::manual ? BlockState::idle : BlockState::offline;
}

bool StorageBlockNode::control_state(std::int32_t control) {
    switch (static_cast<BlockControl>(control)) {
    case BlockControl::available_first:
    case BlockControl::available_second:
        return true;
    case BlockControl::advance_forward_possible: {
        if (!is_waiting_for_manual_advance(train)) {
            return false;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        return request_next_enter(train, visits, true);
    }
    case BlockControl::advance_forward: {
        if (!is_waiting_for_manual_advance(train)) {
            return false;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        auto const entered = request_next_enter(train, visits, false);
        if (entered) {
            state = next_block_is_itself ? BlockState::leaving_forward_to_itself : BlockState::leaving_forward;
        }
        return entered;
    }
    case BlockControl::advance_backward_possible: {
        if (!is_waiting_for_manual_advance(train)) {
            return false;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        return request_prev_enter(train, visits, true);
    }
    case BlockControl::advance_backward: {
        if (!is_waiting_for_manual_advance(train)) {
            return false;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        auto const entered = request_prev_enter(train, visits, false);
        if (entered) {
            state = previous_block_is_itself ? BlockState::leaving_backward_to_itself : BlockState::leaving_backward;
        }
        return entered;
    }
    default:
        return false;
    }
}
}
