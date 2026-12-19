#include "nolimits/station_block_node.hpp"

#include "engine/allege.hpp"
#include "nolimits/block_node_with_section.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/train.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace nolimits {
StationBlockNode::~StationBlockNode() {
    ASSERT(start_trigger_point == nullptr);
    ASSERT(end_trigger_point == nullptr);
}

void StationBlockNode::activate(BlockMode new_mode) {
    mode = new_mode;
    state_machine.detect_flyer_cars();
    train = nullptr;
    next_block_is_itself = false;
    ASSERT(start_trigger_point == nullptr);
    ASSERT(end_trigger_point == nullptr);
    start_trigger_point = build_trigger_point(false, this);
    end_trigger_point = build_trigger_point(true, this);
    if (mode == BlockMode::full_manual) {
        state = BlockState::full_manual_mode;
        return;
    }
    auto const* entry = section->most_overlapping_train;
    if (entry != nullptr) {
        state = BlockState::station;
        train = entry->train;
        state_machine.start_with_train(entry);
        return;
    }
    state_machine.reset_and_leave_synchronizer();
    train = nullptr;
    next_block_is_itself = false;
    state = BlockState::idle;
    state_machine.reset();
}

void StationBlockNode::deactivate() {
    train = nullptr;
    detach_section_trigger_point(start_trigger_point, *this);
    detach_section_trigger_point(end_trigger_point, *this);
    mode = BlockMode::off;
}

bool StationBlockNode::request_enter_from_previous(NLTrain* entering_train, BlockVisits& visits, BlockNode*, bool query_only) {
    ASSERT(entering_train != nullptr);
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
    state_machine.reset();
    return true;
}

void StationBlockNode::cancel_approach(BlockVisits&, BlockNode*) {
    if (state != BlockState::approaching_forward) {
        return;
    }
    train = nullptr;
    state = BlockState::idle;
    state_machine.reset();
}

void StationBlockNode::set_mode(BlockMode new_mode) {
    auto previous_mode = mode;
    mode = new_mode;
    if (new_mode == BlockMode::full_manual) {
        next_block_is_itself = false;
        state = BlockState::full_manual_mode;
        state_machine.reset();
        return;
    }
    if (previous_mode != BlockMode::full_manual) {
        return;
    }
    next_block_is_itself = false;
    auto* most_overlapping_train = section->most_overlapping_train;
    if (most_overlapping_train == nullptr) {
        train = nullptr;
        state = BlockState::idle;
        state_machine.reset();
        return;
    }
    train = most_overlapping_train->train;
    state = BlockState::station;
    state_machine.start_centering(most_overlapping_train, true);
}

bool StationBlockNode::request_enter_from_next(NLTrain* entering_train, BlockVisits&, BlockNode*, bool query_only) {
    ASSERT(entering_train != nullptr);
    if (mode != BlockMode::manual) {
        return false;
    }
    auto idle = state == BlockState::idle;
    if (!idle || query_only) {
        return idle;
    }
    train = entering_train;
    state = BlockState::approaching_backward;
    state_machine.reset();
    return true;
}

StationStateMachine const* StationBlockNode::station() const {
    return &state_machine;
}

bool StationBlockNode::control_state(std::int32_t control) {
    auto const waiting_at_station = [&] {
        return mode == BlockMode::manual && train != nullptr && state == BlockState::station;
    };
    switch (static_cast<BlockControl>(control)) {
    case BlockControl::available_first:
    case BlockControl::available_second:
        return true;
    case BlockControl::advance_forward_possible: {
        if (!waiting_at_station() || !state_machine.is_waiting_for_advance()) {
            return false;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        return request_next_enter(train, visits, true);
    }
    case BlockControl::advance_forward: {
        if (control_state(static_cast<std::int32_t>(BlockControl::advance_forward_possible)) == 0) {
            return false;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        auto const entered = request_next_enter(train, visits, false);
        if (entered) {
            state = next_block_is_itself ? BlockState::leaving_forward_to_itself : BlockState::leaving_forward;
            state_machine.release_train();
        }
        return entered;
    }
    case BlockControl::advance_backward_possible: {
        if (!waiting_at_station()) {
            return false;
        }
        if (!state_machine.is_waiting_for_advance() && !state_machine.is_waiting_for_clear_block() &&
            !state_machine.is_waiting_for_other_stations()) {
            return false;
        }
        if (!state_machine.ready_for_dispatch(false)) {
            return false;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        return request_prev_enter(train, visits, true);
    }
    case BlockControl::advance_backward: {
        if (control_state(static_cast<std::int32_t>(BlockControl::advance_backward_possible)) == 0) {
            return false;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        auto const entered = request_prev_enter(train, visits, false);
        if (entered) {
            state = BlockState::leaving_backward;
            state_machine.release_train();
        }
        return entered;
    }
    default:
        return false;
    }
}

StationBlockNode::StationBlockNode(NLSection* new_section, CustomTrack const* new_custom_track, NLSpecialTrack const* new_special_track,
                                       NLCoaster* new_coaster)
    : BlockNodeWithSection(new_section, new_custom_track, new_special_track, new_coaster), state_machine(new_section) {
}
}
