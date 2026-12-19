#include "nolimits/lift_block_node.hpp"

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
LiftBlockNode::~LiftBlockNode() {
    ASSERT(trigger_point == nullptr);
}

void LiftBlockNode::activate(BlockMode new_mode) {
    mode = new_mode;
    trigger_point = build_trigger_point(false, this);
    next_block_is_itself = false;
    if (new_mode == BlockMode::full_manual) {
        train = nullptr;
        state = BlockState::full_manual_mode;
        section->lift_command = LiftCommand::none;
        section->coupled_lift = nullptr;
        return;
    }
    auto const* most_overlapping_train = section->most_overlapping_train;
    if (most_overlapping_train == nullptr) {
        train = nullptr;
        state = BlockState::idle;
        return;
    }
    train = most_overlapping_train->train;
    state = BlockState::passing_forward_to_trigger;
}

void LiftBlockNode::deactivate() {
    detach_section_trigger_point(trigger_point, *this);
    mode = BlockMode::off;
}

void LiftBlockNode::update(float) {
    auto reset_to_idle = [&] {
        train = nullptr;
        state = BlockState::idle;
        next_block_is_itself = false;
    };
    auto run_lift = [&](std::uint8_t lift_state) {
        section->lift_command = static_cast<LiftCommand>(lift_state);
        section->coupled_lift = nullptr;
    };
    auto lift_state_for_occupancy = [&] {
        return train_count == 0 ? std::uint8_t{2} : std::uint8_t{1};
    };
    switch (state) {
    case BlockState::idle:
        run_lift(train_count == 0 ? 2 : 0);
        return;
    case BlockState::approaching_forward: {
        if (train == nullptr) {
            reset_to_idle();
            return;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        run_lift(lift_state_for_occupancy());
        request_next_enter(train, visits, true);
        if (section->train_count != 0) {
            state = BlockState::passing_forward_to_trigger;
        }
        return;
    }
    case BlockState::leaving_forward:
        if (train_count == 0) {
            reset_to_idle();
            return;
        }
        run_lift(1);
        return;
    case BlockState::leaving_forward_to_itself:
        run_lift(lift_state_for_occupancy());
        return;
    case BlockState::passing_forward_to_trigger: {
        auto const* entry = section->train_entry(train);
        if (entry == nullptr) {
            state = BlockState::approaching_forward;
            return;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        run_lift(1);
        request_next_enter(train, visits, true);
        if (entry->front_distance >= section->trigger_distance) {
            state = BlockState::waiting_for_clear_block;
        }
        return;
    }
    case BlockState::waiting_for_clear_block: {
        if (section->train_entry(train) == nullptr) {
            reset_to_idle();
            return;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        if (mode != BlockMode::automatic) {
            run_lift(0);
            if (request_next_enter(train, visits, true)) {
                state = BlockState::waiting_for_advance;
            }
            return;
        }
        if (!request_next_enter(train, visits, false)) {
            run_lift(0);
            return;
        }
        run_lift(1);
        state = next_block_is_itself ? BlockState::leaving_forward_to_itself : BlockState::leaving_forward;
        return;
    }
    case BlockState::waiting_for_advance:
        if (section->train_entry(train) == nullptr) {
            reset_to_idle();
            return;
        }
        run_lift(0);
        if (mode == BlockMode::automatic) {
            state = BlockState::waiting_for_clear_block;
        }
        return;
    default:
        run_lift(0);
        return;
    }
}

void LiftBlockNode::set_mode(BlockMode new_mode) {
    auto previous_mode = mode;
    mode = new_mode;
    if (new_mode == BlockMode::full_manual) {
        next_block_is_itself = false;
        train = nullptr;
        state = BlockState::full_manual_mode;
        section->lift_command = LiftCommand::none;
        section->coupled_lift = nullptr;
        return;
    }
    if (previous_mode != BlockMode::full_manual && previous_mode != BlockMode::off) {
        return;
    }
    next_block_is_itself = false;
    auto const* most_overlapping_train = section->most_overlapping_train;
    if (most_overlapping_train == nullptr) {
        train = nullptr;
        state = BlockState::idle;
        return;
    }
    train = most_overlapping_train->train;
    state = BlockState::passing_forward_to_trigger;
}

bool LiftBlockNode::request_enter_from_previous(NLTrain* entering_train, BlockVisits& visits, BlockNode*, bool query_only) {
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
    return true;
}

void LiftBlockNode::cancel_approach(BlockVisits&, BlockNode*) {
    if (state != BlockState::approaching_forward) {
        return;
    }
    train = nullptr;
    state = BlockState::idle;
}

bool LiftBlockNode::control_state(std::int32_t control) {
    switch (static_cast<BlockControl>(control)) {
    case BlockControl::available_first:
    case BlockControl::available_second:
        return true;
    case BlockControl::advance_forward_possible: {
        if (mode != BlockMode::manual) {
            return false;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        if (state != BlockState::waiting_for_advance) {
            return false;
        }
        if (train == nullptr) {
            return false;
        }
        return request_next_enter(train, visits, true);
    }
    case BlockControl::advance_forward: {
        if (mode != BlockMode::manual) {
            return false;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        if (state != BlockState::waiting_for_advance) {
            return false;
        }
        if (train != nullptr && request_next_enter(train, visits, false)) {
            state = next_block_is_itself ? BlockState::leaving_forward_to_itself : BlockState::leaving_forward;
        }
        return false;
    }
    default:
        return false;
    }
}
}
