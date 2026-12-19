#include "nolimits/brake_block_node.hpp"

#include "engine/allege.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/section.hpp"
#include "nolimits/train.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace nolimits {
BrakeBlockNode::~BrakeBlockNode() {
    ASSERT(trigger_point == nullptr);
}

void BrakeBlockNode::activate(BlockMode new_mode) {
    mode = new_mode;
    train = nullptr;
    waited_time = 0;
    if (section == nullptr) {
        return;
    }
    trigger_point = build_trigger_point(false, this);
    next_block_is_itself = false;
    train = nullptr;
    if (new_mode == BlockMode::full_manual) {
        state = BlockState::full_manual_mode;
        return;
    }
    state = BlockState::offline;
    if (section == nullptr || section->most_overlapping_train == nullptr) {
        state = BlockState::idle;
        next_block_is_itself = false;
        return;
    }
    auto* const overlapping_train = section->most_overlapping_train->train;
    ASSERT(overlapping_train != nullptr);
    train = overlapping_train;
    state = BlockState::passing_forward_to_trigger;
}

void BrakeBlockNode::deactivate() {
    detach_section_trigger_point(trigger_point, *this);
    mode = BlockMode::off;
}

void BrakeBlockNode::set_mode(BlockMode new_mode) {
    auto previous_mode = mode;
    mode = new_mode;
    if (section == nullptr) {
        return;
    }
    if (new_mode == BlockMode::full_manual) {
        next_block_is_itself = false;
        train = nullptr;
        state = BlockState::full_manual_mode;
        return;
    }
    if (previous_mode != BlockMode::full_manual && previous_mode != BlockMode::off) {
        return;
    }
    next_block_is_itself = false;
    train = nullptr;
    state = BlockState::offline;
    auto const* most_overlapping_train = section->most_overlapping_train;
    if (most_overlapping_train == nullptr) {
        state = BlockState::idle;
        next_block_is_itself = false;
        return;
    }
    ASSERT(most_overlapping_train->train != nullptr);
    train = most_overlapping_train->train;
    state = BlockState::passing_forward_to_trigger;
}

bool BrakeBlockNode::request_enter_from_previous(NLTrain* entering_train, BlockVisits& visits, BlockNode*, bool query_only) {
    ASSERT(entering_train != nullptr);
    if (section == nullptr) {
        return request_next_enter(entering_train, visits, query_only);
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

bool BrakeBlockNode::request_enter_from_next(NLTrain* entering_train, BlockVisits&, BlockNode*, bool query_only) {
    ASSERT(entering_train != nullptr);
    if (mode != BlockMode::manual) {
        return false;
    }
    if (section == nullptr || state != BlockState::idle || !section->settings.transport_enabled) {
        return false;
    }
    auto const acceleration = section->settings.transport_acceleration;
    auto const accelerating = acceleration > 0.0;
    if (acceleration <= 0.0 || query_only) {
        return accelerating;
    }
    train = entering_train;
    state = BlockState::approaching_backward;
    return true;
}

void BrakeBlockNode::cancel_approach(BlockVisits&, BlockNode*) {
    if (state != BlockState::approaching_forward) {
        return;
    }
    train = nullptr;
    state = BlockState::idle;
}

bool BrakeBlockNode::control_state(std::int32_t control) {
    switch (static_cast<BlockControl>(control)) {
    case BlockControl::available_first:
    case BlockControl::available_second:
        return true;
    case BlockControl::advance_forward_possible: {
        if (section == nullptr || !is_waiting_for_manual_advance(train)) {
            return false;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        return request_next_enter(train, visits, true);
    }
    case BlockControl::advance_forward: {
        if (section == nullptr || !is_waiting_for_manual_advance(train)) {
            return false;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        auto const entered = request_next_enter(train, visits, false);
        if (entered) {
            ASSERT(train != nullptr);
            state = next_block_is_itself ? BlockState::leaving_forward_to_itself : BlockState::leaving_forward;
        }
        return entered;
    }
    case BlockControl::advance_backward_possible: {
        if (section == nullptr || !is_waiting_for_manual_advance(train)) {
            return false;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        return request_prev_enter(train, visits, true);
    }
    case BlockControl::advance_backward: {
        if (section == nullptr || !is_waiting_for_manual_advance(train)) {
            return false;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        auto const entered = request_prev_enter(train, visits, false);
        if (entered) {
            ASSERT(train != nullptr);
            state = BlockState::leaving_backward;
        }
        return entered;
    }
    default:
        return false;
    }
}
}
