#include "nolimits/block_system.hpp"

#include "engine/allege.hpp"
#include "nolimits/brake_block_node.hpp"
#include "nolimits/brake_device.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/device.hpp"
#include "nolimits/fork_switch_block_node.hpp"
#include "nolimits/lift_block_node.hpp"
#include "nolimits/lift_device.hpp"
#include "nolimits/merge_switch_block_node.hpp"
#include "nolimits/section.hpp"
#include "nolimits/section_control.hpp"
#include "nolimits/section_node_state.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/station.hpp"
#include "nolimits/station_block_node.hpp"
#include "nolimits/station_gates_device.hpp"
#include "nolimits/station_platform_device.hpp"
#include "nolimits/storage_block_node.hpp"
#include "nolimits/switch_block_node.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/switchable_device.hpp"
#include "nolimits/track_range.hpp"
#include "nolimits/train.hpp"
#include "nolimits/transfer_block_node.hpp"
#include "nolimits/transfer_table_special_track.hpp"
#include "nolimits/transport_device.hpp"
#include "nolimits/units.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {

constexpr double CREEP_TRANSPORT_SPEED = 25.0 / 18.0;
constexpr double CREEP_TRANSPORT_ACCELERATION = units::acceleration(0.2);
constexpr double CREEP_TRANSPORT_DECELERATION = units::acceleration(0.2);
constexpr double PARKING_TOLERANCE = 0.001;

void transport_backward(NLSection* section) {
    release_section_devices(section);
    section->brake_command = BrakeCommand::trim_behind_position;
    section->transport_command = TransportCommand::run_while_brake_open;
    section->transport_speed = -CREEP_TRANSPORT_SPEED;
    section->transport_acceleration = CREEP_TRANSPORT_ACCELERATION;
    section->transport_deceleration = CREEP_TRANSPORT_DECELERATION;
}

void leave_forward(NLSection* section) {
    open_brakes(section);
    if (section->settings.brake_opened_by_transport) {
        section->transport_command = TransportCommand::run;
        section->transport_speed = section->settings.launch_speed;
        section->transport_acceleration = section->settings.launch_acceleration;
        section->transport_deceleration = section->settings.transport_deceleration;
        return;
    }
    section->brake_command = BrakeCommand::trim_behind_position;
    section->transport_command = TransportCommand::run_while_brake_open;
    section->transport_speed = section->settings.transport_speed;
    section->transport_acceleration = section->settings.transport_acceleration;
    section->transport_deceleration = section->settings.transport_deceleration;
}

double stop_reference_distance(NLSection const* section, TrainOnSection const* entry) {
    return section->brake_position_at_center ? entry->center_distance : entry->front_distance;
}

bool triggered_by(engine::IntrusivePointer<TrackTriggerPoint> const& trigger_point, NLTrackTrigger const* trigger) {
    return trigger_point != nullptr && trigger_point->trigger.get() == trigger;
}
}

void BrakeBlockNode::update(float time_step) {
    if (section == nullptr) {
        return;
    }
    auto reset_to_idle = [&] {
        train = nullptr;
        state = BlockState::idle;
        next_block_is_itself = false;
    };
    switch (state) {
    case BlockState::approaching_forward: {
        if (train == nullptr) {
            reset_to_idle();
            return;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        request_next_enter(train, visits, true);
        if (!section->contains_train(train)) {
            open_brakes(section);
            if (section->brake_position <= 0.0 && !section->brake_position_at_center) {
                section->brake_command = BrakeCommand::closed;
            }
            return;
        }
        ASSERT(train != nullptr);

        state = BlockState::passing_forward_to_trigger;
        return;
    }
    case BlockState::approaching_backward:
        if (train == nullptr) {
            reset_to_idle();
            return;
        }
        if (!section->contains_train(train)) {
            close_brakes(section);
            return;
        }
        ASSERT(train != nullptr);

        state = BlockState::passing_backward_to_trigger;
        return;
    case BlockState::leaving_forward:
        if (train_count == 0) {
            reset_to_idle();
            return;
        }
        leave_forward(section);
        return;
    case BlockState::leaving_forward_to_itself:
        leave_forward(section);
        return;
    case BlockState::leaving_backward:
        if (train_count == 0) {
            reset_to_idle();
            return;
        }
        transport_backward(section);
        return;
    case BlockState::full_manual_mode:
        open_brakes(section);
        return;
    case BlockState::passing_forward_to_trigger: {
        auto const* entry = section->train_entry(train);
        if (entry == nullptr) {
            ASSERT(train != nullptr);

            state = BlockState::approaching_forward;
            return;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        request_next_enter(train, visits, true);
        if (section->settings.type != SectionType::brake || !(stop_reference_distance(section, entry) >= section->brake_position)) {
            release_section_devices(section);
            section->brake_command = BrakeCommand::trim_behind_position;
            section->transport_command = TransportCommand::run_while_brake_open;
            section->transport_speed = section->settings.transport_speed;
            section->transport_acceleration = section->settings.transport_acceleration;
            section->transport_deceleration = section->settings.transport_deceleration;
            return;
        }
        if (section->settings.complete_stop) {
            ASSERT(train != nullptr);

            state = BlockState::complete_stopping;
        } else {
            ASSERT(train != nullptr);

            state = BlockState::waiting_for_clear_block;
        }
        return;
    }
    case BlockState::passing_backward_to_trigger: {
        auto const* entry = section->train_entry(train);
        if (entry == nullptr) {
            reset_to_idle();
            return;
        }
        if (section->settings.type != SectionType::brake || !(stop_reference_distance(section, entry) < section->brake_position)) {
            transport_backward(section);
            return;
        }
        ASSERT(train != nullptr);

        state = BlockState::waiting_for_clear_block;
        return;
    }
    case BlockState::waiting_for_clear_block: {
        if (section->train_entry(train) == nullptr) {
            reset_to_idle();
            return;
        }
        if (mode != BlockMode::automatic) {
            BlockVisits forward_visits = {BlockVisit{.node = this}};
            BlockVisits backward_visits = {BlockVisit{.node = this}};
            if (request_next_enter(train, forward_visits, true) ||
                request_prev_enter(train, backward_visits, true)) {
                ASSERT(train != nullptr);

                waited_time = 0;
                state = BlockState::waiting_for_advance;
            } else {
                close_brakes(section);
            }
            return;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        if (!request_next_enter(train, visits, false)) {
            close_brakes(section);
            return;
        }
        ASSERT(train != nullptr);

        state = next_block_is_itself ? BlockState::leaving_forward_to_itself : BlockState::leaving_forward;
        return;
    }
    case BlockState::waiting_for_advance:
        if (section->train_entry(train) == nullptr) {
            reset_to_idle();
            return;
        }
        if (mode == BlockMode::automatic) {
            ASSERT(train != nullptr);

            state = BlockState::waiting_for_clear_block;
            return;
        }
        close_brakes(section);
        return;
    case BlockState::complete_stopping: {
        if (section->train_entry(train) == nullptr) {
            reset_to_idle();
            return;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        request_next_enter(train, visits, true);
        if (!(train->standstill_time >= 0.1)) {
            close_brakes(section);
        } else if (!(section->settings.wait_time > 0.0)) {
            state = BlockState::waiting_for_clear_block;
        } else {
            waited_time = 0;
            state = BlockState::wait_time_pause;
        }
        return;
    }
    case BlockState::wait_time_pause: {
        if (section->train_entry(train) == nullptr) {
            reset_to_idle();
            return;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        request_next_enter(train, visits, true);
        waited_time = waited_time + time_step;
        if (!(section->settings.wait_time <= static_cast<double>(waited_time))) {
            close_brakes(section);
        } else {
            ASSERT(train != nullptr);

            state = BlockState::waiting_for_clear_block;
        }
        return;
    }
    default:
        close_brakes(section);
        return;
    }
}

void BrakeBlockNode::train_entered(NLTrackTrigger const* trigger, NLTrain* passing_train) {
    if (!triggered_by(trigger_point, trigger) || state != BlockState::leaving_forward_to_itself) {
        return;
    }
    train = passing_train;
    state = BlockState::approaching_forward;
}

void StorageBlockNode::update(float) {
    auto reset_to_idle = [&] {
        train = nullptr;
        next_block_is_itself = false;
        previous_block_is_itself = false;
        state = BlockState::idle;
    };
    auto transport = [&](double direction_speed) {
        train->control(TrainControl::unlash_from_track, 0.0);
        section->transport_command = TransportCommand::run;
        section->transport_speed = direction_speed;
        section->transport_acceleration = CREEP_TRANSPORT_ACCELERATION;
        section->transport_deceleration = CREEP_TRANSPORT_DECELERATION;
    };
    auto park_train = [&] {
        train->control(TrainControl::lash_to_track, 0.0);
        open_brakes(section);
        state = BlockState::waiting_for_clear_block;
    };
    switch (state) {
    case BlockState::approaching_forward:
        if (section->train_entry(train) == nullptr) {
            open_brakes(section);
            return;
        }
        state = BlockState::passing_forward_to_trigger;
        return;
    case BlockState::approaching_backward:
        if (section->train_entry(train) == nullptr) {
            open_brakes(section);
            return;
        }
        state = BlockState::passing_backward_to_trigger;
        return;
    case BlockState::leaving_forward:
    case BlockState::leaving_forward_to_itself:
        if (section->train_entry(train) == nullptr) {
            reset_to_idle();
            return;
        }
        transport(CREEP_TRANSPORT_SPEED);
        return;
    case BlockState::leaving_backward:
    case BlockState::leaving_backward_to_itself:
        if (section->train_entry(train) == nullptr) {
            reset_to_idle();
            return;
        }
        transport(-CREEP_TRANSPORT_SPEED);
        return;
    case BlockState::full_manual_mode:
        return;
    case BlockState::passing_forward_to_trigger: {
        auto const* entry = section->train_entry(train);
        if (entry == nullptr) {
            state = BlockState::approaching_forward;
            return;
        }
        if (entry->center_distance >= section->lift_slowdown_position + -PARKING_TOLERANCE) {
            park_train();
            return;
        }
        transport(CREEP_TRANSPORT_SPEED);
        return;
    }
    case BlockState::passing_backward_to_trigger: {
        auto const* entry = section->train_entry(train);
        if (entry == nullptr) {
            state = BlockState::approaching_backward;
            return;
        }
        if (entry->center_distance <= section->lift_slowdown_position + PARKING_TOLERANCE) {
            park_train();
            return;
        }
        transport(-CREEP_TRANSPORT_SPEED);
        return;
    }
    case BlockState::waiting_for_clear_block: {
        if (section->train_entry(train) == nullptr) {
            reset_to_idle();
            return;
        }
        BlockVisits forward_visits = {BlockVisit{.node = this}};
        BlockVisits backward_visits = {BlockVisit{.node = this}};
        if (request_next_enter(train, forward_visits, true) ||
            request_prev_enter(train, backward_visits, true)) {
            state = BlockState::waiting_for_advance;
        }
        open_brakes(section);
        return;
    }
    case BlockState::waiting_for_advance: {
        if (section->train_entry(train) == nullptr) {
            reset_to_idle();
            return;
        }
        BlockVisits forward_visits = {BlockVisit{.node = this}};
        BlockVisits backward_visits = {BlockVisit{.node = this}};
        if (!request_next_enter(train, forward_visits, true) &&
            !request_prev_enter(train, backward_visits, true)) {
            state = BlockState::waiting_for_clear_block;
        }
        open_brakes(section);
        return;
    }
    default:
        open_brakes(section);
        return;
    }
}

void StorageBlockNode::train_entered(NLTrackTrigger const* trigger, NLTrain* passing_train) {
    auto const velocity = passing_train->velocity;
    if (velocity > 0.0) {
        if (triggered_by(start_trigger_point, trigger) && state == BlockState::leaving_forward_to_itself) {
            train = passing_train;
            state = BlockState::approaching_forward;
        }
        return;
    }
    if (velocity < 0.0 && triggered_by(end_trigger_point, trigger) && state == BlockState::leaving_backward_to_itself) {
        train = passing_train;
        state = BlockState::approaching_backward;
    }
}

void LiftBlockNode::train_entered(NLTrackTrigger const* trigger, NLTrain* passing_train) {
    if (!triggered_by(trigger_point, trigger) || state != BlockState::leaving_forward_to_itself) {
        return;
    }
    train = passing_train;
    state = BlockState::approaching_forward;
}

void StationBlockNode::update(float time_step) {
    state_machine.update(time_step);
    auto reset_to_idle = [&] {
        train = nullptr;
        next_block_is_itself = false;
        state = BlockState::idle;
        state_machine.reset();
    };
    auto leave = [&] {
        state = next_block_is_itself ? BlockState::leaving_forward_to_itself : BlockState::leaving_forward;
        state_machine.release_train();
    };
    auto request_next = [&](NLTrain* requesting_train, bool query_only) {
        BlockVisits visits = {BlockVisit{.node = this}};
        return request_next_enter(requesting_train, visits, query_only);
    };
    switch (state) {
    case BlockState::approaching_forward: {
        close_brakes(section);
        auto const* entry = section->train_entry(train);
        if (entry == nullptr) {
            return;
        }
        train = entry->train;
        if (remaining_pass_throughs < 1) {
            state = BlockState::station;
            state_machine.enter_forward(entry);
            return;
        }
        remaining_pass_throughs = remaining_pass_throughs - 1;
        state = BlockState::pass_through;
        pass_through_speed = entry->train->velocity;
        return;
    }
    case BlockState::approaching_backward: {
        close_brakes(section);
        auto const* entry = section->train_entry(train);
        if (entry == nullptr) {
            return;
        }
        train = entry->train;
        state = BlockState::station;
        state_machine.enter_backward(entry);
        return;
    }
    case BlockState::leaving_forward:
    case BlockState::leaving_forward_to_itself:
        if (train_count == 0) {
            reset_to_idle();
            return;
        }
        section->brake_command = BrakeCommand::open;
        section->transport_command = TransportCommand::run;
        release_section_devices(section);
        if (section->settings.brake_opened_by_transport) {
            section->transport_speed = section->settings.launch_speed;
            section->transport_acceleration = section->settings.launch_acceleration;
        } else {
            section->transport_speed = section->settings.transport_speed;
            section->transport_acceleration = section->settings.transport_acceleration;
        }
        section->transport_deceleration = section->settings.transport_deceleration;
        return;
    case BlockState::leaving_backward:
        if (train_count == 0) {
            reset_to_idle();
            return;
        }
        section->brake_command = BrakeCommand::open;
        section->transport_command = TransportCommand::run;
        release_section_devices(section);
        section->transport_speed = -CREEP_TRANSPORT_SPEED;
        section->transport_acceleration = CREEP_TRANSPORT_ACCELERATION;
        section->transport_deceleration = CREEP_TRANSPORT_DECELERATION;
        return;
    case BlockState::full_manual_mode:
        open_brakes(section);
        return;
    case BlockState::station: {
        auto const* entry = section->train_entry(train);
        if (entry == nullptr) {
            reset_to_idle();
            return;
        }
        if (state_machine.is_waiting_for_clear_block()) {
            if (request_next(entry->train, true)) {
                state_machine.clear_block_found();
            }
            return;
        }
        if (state_machine.is_waiting_for_other_stations()) {
            if (!request_next(entry->train, true)) {
                state_machine.return_to_waiting_for_clear_block();
            }
            return;
        }
        if (!state_machine.is_waiting_for_advance()) {
            return;
        }
        if (mode == BlockMode::manual) {
            if (!request_next(entry->train, true)) {
                state_machine.return_to_waiting_for_clear_block();
            }
            return;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        if (request_next_enter(entry->train, visits, false)) {
            remaining_pass_throughs = section->settings.pass_through_count;
            train = entry->train;
            leave();
        } else {
            state_machine.return_to_waiting_for_clear_block();
        }
        return;
    }
    case BlockState::pass_through: {
        auto const* entry = section->train_entry(train);
        if (entry == nullptr) {
            reset_to_idle();
            return;
        }
        auto const offset = section->length * -0.5 + entry->center_distance + state_machine.center_offset;
        if (!(offset > 0.0)) {
            open_brakes(section);
            if (!section->settings.transport_enabled) {
                return;
            }
            section->transport_command = TransportCommand::run;
            section->transport_speed = pass_through_speed;
            section->transport_acceleration = section->settings.transport_acceleration;
            section->transport_deceleration = section->settings.transport_deceleration;
            return;
        }
        BlockVisits visits = {BlockVisit{.node = this}};
        if (!request_next_enter(train, visits, false)) {
            close_brakes(section);
            return;
        }
        leave();
        return;
    }
    default:
        close_brakes(section);
        return;
    }
}

void StationBlockNode::bogie_passed(NLTrackTrigger const* trigger, NLTrain* passing_train, std::int32_t gear_index, std::int32_t, std::int32_t bogie_index,
                                    std::int32_t) {
    if (bogie_index != 0 || (!triggered_by(start_trigger_point, trigger) && !triggered_by(end_trigger_point, trigger))) {
        return;
    }
    passing_train->control(TrainControl::lock_spin, gear_index);
    passing_train->control(TrainControl::lock_swing, gear_index);
}

void StationBlockNode::train_entered(NLTrackTrigger const* trigger, NLTrain* passing_train) {
    if (!triggered_by(start_trigger_point, trigger) || state != BlockState::leaving_forward_to_itself) {
        return;
    }
    train = passing_train;
    state = BlockState::approaching_forward;
    state_machine.reset();
}

namespace {
enum class BlockVisitTag {
    transfer_enter_from_previous,
    transfer_enter_from_next,
    transfer_next_enter,
    transfer_prev_enter,
    merge_switch_enter_from_previous,
    merge_switch_enter_from_next,
    merge_switch_prev_enter,
    fork_switch_enter_from_previous,
    fork_switch_enter_from_next,
};

std::atomic<std::int32_t> block_visit_counter = 0;

template <BlockVisitTag tag>
std::int32_t block_visit_tag() {
    static std::int32_t const value = ++block_visit_counter;
    return value;
}

}

bool TransferBlockNode::request_enter_from_previous(NLTrain* entering_train, BlockVisits& visits, BlockNode* previous, bool query_only) {
    ASSERT(entering_train != nullptr);
    auto& node = *this;
    if (!visit_once(visits, &node, block_visit_tag<BlockVisitTag::transfer_enter_from_previous>())) {
        return false;
    }
    auto const mode = node.mode;
    if (mode == BlockMode::automatic && drop_cycle) {
        if (drop_phase != DropPhase::waiting_for_train) {
            return false;
        }
        auto const state = transfer_table->state;
        if (state != transfer_table->entry_state()) {
            return false;
        }
        ASSERT_VECTOR_INDEX(static_cast<std::size_t>(state), node.prev_nodes.size());
        if (node.prev_nodes[state] != previous) {
            return false;
        }
        return BrakeBlockNode::request_enter_from_previous(entering_train, visits, previous, query_only);
    }
    auto const state = transfer_table->state;
    if (state == -1) {
        return false;
    }
    ASSERT_VECTOR_INDEX(static_cast<std::size_t>(state), node.prev_nodes.size());
    if (node.prev_nodes[state] == previous) {
        return BrakeBlockNode::request_enter_from_previous(entering_train, visits, previous, query_only);
    }
    if (mode == BlockMode::automatic) {
        node.coaster->add_error("Deadlock situation detected. A transfer track is in the wrong switch position.");
    }
    return false;
}

bool TransferBlockNode::request_enter_from_next(NLTrain* entering_train, BlockVisits& visits, BlockNode* next, bool query_only) {
    ASSERT(entering_train != nullptr);
    auto& node = *this;
    if (!visit_once(visits, &node, block_visit_tag<BlockVisitTag::transfer_enter_from_next>())) {
        return false;
    }
    if (node.mode != BlockMode::manual) {
        return false;
    }
    auto const state = transfer_table->state;
    if (state == -1) {
        return false;
    }
    ASSERT_VECTOR_INDEX(static_cast<std::size_t>(state), node.next_nodes.size());
    if (node.next_nodes[state] != next) {
        return false;
    }
    return BrakeBlockNode::request_enter_from_next(entering_train, visits, next, query_only);
}

bool TransferBlockNode::request_next_enter(NLTrain* entering_train, BlockVisits& visits, bool query_only) {
    ASSERT(entering_train != nullptr);
    auto& node = *this;
    if (!visit_once(visits, &node, block_visit_tag<BlockVisitTag::transfer_next_enter>())) {
        return false;
    }
    auto const mode = node.mode;
    if (mode == BlockMode::automatic && drop_cycle) {
        auto const around_drop = DropPhase::waiting_for_exit_block <= drop_phase && drop_phase <= DropPhase::waiting_after_drop;
        if (!around_drop && drop_phase != DropPhase::releasing_train) {
            cancel_exit_reservation();
            return false;
        }
        auto const exit = transfer_table->exit_state();
        if (exit < 0 || static_cast<std::size_t>(exit) >= node.next_nodes.size() || node.next_nodes[exit] == nullptr) {
            node.coaster->add_error("Deadlock situation detected. A transfer track has no following block.");
            return false;
        }
        auto* next = node.next_nodes[exit];
        if (!exit_block_reserved) {
            if (next->request_enter_from_previous(entering_train, visits, &node, query_only)) {
                exit_block_reserved = true;
            } else if (!exit_block_reserved) {
                return false;
            }
        }
        if (drop_phase == DropPhase::waiting_for_exit_block) {
            drop_phase = DropPhase::waiting_before_drop;
        }
        return drop_phase == DropPhase::releasing_train;
    }
    auto const state = transfer_table->state;
    if (state == -1) {
        if (mode == BlockMode::automatic) {
            node.coaster->add_error("Deadlock situation detected. A transfer track has no following block.");
        }
        return false;
    }
    ASSERT_VECTOR_INDEX(static_cast<std::size_t>(state), node.next_nodes.size());
    auto* next = node.next_nodes[state];
    if (next == nullptr) {
        if (mode == BlockMode::automatic) {
            node.coaster->add_error("Deadlock situation detected. A transfer track has no following block.");
        }
        return false;
    }
    return next->request_enter_from_previous(entering_train, visits, &node, query_only);
}

bool TransferBlockNode::request_prev_enter(NLTrain* entering_train, BlockVisits& visits, bool query_only) {
    ASSERT(entering_train != nullptr);
    auto& node = *this;
    if (!visit_once(visits, &node, block_visit_tag<BlockVisitTag::transfer_prev_enter>())) {
        return false;
    }
    if (node.mode != BlockMode::manual) {
        return false;
    }
    auto const state = transfer_table->state;
    if (state == -1) {
        return false;
    }
    ASSERT_VECTOR_INDEX(static_cast<std::size_t>(state), node.prev_nodes.size());
    auto* previous = node.prev_nodes[state];
    if (previous == nullptr) {
        return false;
    }
    return previous->request_enter_from_next(entering_train, visits, &node, query_only);
}

namespace {
struct TransferExtensionLines {
    char const* track_expression = nullptr;
    std::int32_t track_line = 0;
    std::int32_t next_track_line = 0;
    std::int32_t previous_line = 0;
};
}

namespace {
constexpr double SWITCH_TRIGGER_DISTANCE = 0.1;

bool trigger_occupied(engine::IntrusivePointer<TrackTriggerPoint> const& point) {
    return point != nullptr && point->trigger->inside_trains != 0;
}

}

namespace {
struct SwitchExtensionLines {
    std::int32_t track = 0;
    std::int32_t merge_previous = 0;
    std::int32_t fork_previous = 0;
    std::int32_t first_branch = 0;
    std::int32_t first_shared_connection = 0;
    std::int32_t first_connection = 0;
    std::int32_t second_branch = 0;
    std::int32_t second_shared_connection = 0;
    std::int32_t second_connection = 0;
};

struct SwitchRangeLines {
    std::int32_t empty = 0;
    std::int32_t track_index = 0;
    std::int32_t count = 0;
};
}

void ForkSwitchBlockNode::activate(BlockMode new_mode) {
    auto& node = *this;
    node.mode = new_mode;
    train = nullptr;
    auto const& special_track = (*switch_track);
    entry_trigger_point = node.build_previous_connection_trigger_point(&special_track, 0, this, SWITCH_TRIGGER_DISTANCE);
    first_exit_trigger_point = node.build_next_connection_trigger_point(switch_track, 0, this, SWITCH_TRIGGER_DISTANCE);
    second_exit_trigger_point = node.build_next_connection_trigger_point(switch_track, 1, this, SWITCH_TRIGGER_DISTANCE);
    train = nullptr;
    if (new_mode == BlockMode::full_manual) {
        node.state = BlockState::full_manual_mode;
        return;
    }
    preferred_switch = opposite_switch(switch_track->state);
    new_preferred_switch = -1;
    node.state = BlockState::idle;
}

bool ForkSwitchBlockNode::request_enter_from_previous(NLTrain* entering_train, BlockVisits& visits, BlockNode* previous, bool query_only) {
    auto& node = *this;
    ASSERT(entering_train != nullptr);
    ASSERT(node.prev_nodes.size() == 1 && node.prev_nodes[0] == previous);
    ASSERT(node.next_nodes.size() == 2);
    auto* first_next = node.next_nodes[0];
    auto* second_next = node.next_nodes[1];
    if (!visit_once(visits, &node, block_visit_tag<BlockVisitTag::fork_switch_enter_from_previous>())) {
        return false;
    }
    auto const mode = node.mode;
    auto const state = node.state;
    if (mode != BlockMode::automatic) {
        if (state != BlockState::idle) {
            return false;
        }
        auto const switch_state = switch_track->state;
        if (switch_state == -1) {
            return false;
        }
        auto* next = node.next_nodes[switch_state];
        if (next == nullptr) {
            return false;
        }
        auto const entered = next->request_enter_from_previous(entering_train, visits, &node, query_only);
        if (!entered || query_only) {
            return entered;
        }
        train = entering_train;
        node.state = BlockState::approaching_forward;
        preferred_switch = switch_state;
        return true;
    }
    if (state == BlockState::reserved) {
        auto const wanted = new_preferred_switch;
        ASSERT(wanted != -1);
        if (wanted != switch_track->state) {
            switch_track->request_selected_state(wanted);
        }
        if (query_only) {
            return node.next_nodes[new_preferred_switch]->request_enter_from_previous(entering_train, visits, &node, true);
        }
        auto const switch_state = switch_track->state;
        if (switch_state != new_preferred_switch) {
            return false;
        }
        if (!node.next_nodes[switch_state]->request_enter_from_previous(entering_train, visits, &node, false)) {
            return false;
        }
        train = entering_train;
        node.state = BlockState::approaching_forward;
        preferred_switch = new_preferred_switch;
        return true;
    }
    if (state != BlockState::idle) {
        return false;
    }
    if (first_next != nullptr && second_next != nullptr) {
        auto const first_free = first_next->request_enter_from_previous(entering_train, visits, &node, true);
        auto const second_free = second_next->request_enter_from_previous(entering_train, visits, &node, true);
        if (first_free && second_free) {
            new_preferred_switch = opposite_switch(preferred_switch);
        } else if (first_free) {
            new_preferred_switch = 0;
        } else if (second_free) {
            new_preferred_switch = 1;
        } else {
            return false;
        }
        node.state = BlockState::reserved;
        return false;
    }
    if (first_next != nullptr) {
        if (!first_next->request_enter_from_previous(entering_train, visits, &node, true)) {
            return false;
        }
        new_preferred_switch = 0;
        node.state = BlockState::reserved;
        return false;
    }
    if (second_next != nullptr) {
        if (!second_next->request_enter_from_previous(entering_train, visits, &node, true)) {
            return false;
        }
        new_preferred_switch = 1;
        node.state = BlockState::reserved;
        return false;
    }
    if (!query_only) {
        node.coaster->add_error("Deadlock situation detected. A fork track has no following block.");
    }
    return false;
}

bool ForkSwitchBlockNode::request_enter_from_next(NLTrain* entering_train, BlockVisits& visits, BlockNode* next, bool query_only) {
    auto& node = *this;
    ASSERT(entering_train != nullptr);
    if (!visit_once(visits, &node, block_visit_tag<BlockVisitTag::fork_switch_enter_from_next>())) {
        return false;
    }
    if (node.mode != BlockMode::manual || node.state != BlockState::idle) {
        return false;
    }
    auto const switch_state = switch_track->state;
    if (switch_state == -1) {
        return false;
    }
    ASSERT_VECTOR_INDEX(static_cast<std::size_t>(switch_state), node.next_nodes.size());
    if (node.next_nodes[switch_state] != next) {
        return false;
    }
    if (node.prev_nodes.empty()) {
        return false;
    }
    auto* previous = node.prev_nodes[0];
    if (previous == nullptr) {
        return false;
    }
    auto const entered = previous->request_enter_from_next(entering_train, visits, next, query_only);
    if (entered && !query_only) {
        node.state = BlockState::approaching_backward;
        train = entering_train;
        return true;
    }
    return entered;
}

bool ForkSwitchBlockNode::triggers_occupied() const {
    return trigger_occupied(entry_trigger_point) || trigger_occupied(first_exit_trigger_point) || trigger_occupied(second_exit_trigger_point);
}

void ForkSwitchBlockNode::train_left(NLTrackTrigger const* trigger, NLTrain* leaving_train) {
    auto& node = *this;
    if (node.state == BlockState::approaching_backward) {
        if (!triggered_by(entry_trigger_point, trigger)) {
            return;
        }
    } else if (node.state == BlockState::approaching_forward) {
        if (!triggered_by(first_exit_trigger_point, trigger) && !triggered_by(second_exit_trigger_point, trigger)) {
            return;
        }
    } else {
        return;
    }
    if (train != leaving_train) {
        return;
    }
    train = nullptr;
    node.state = BlockState::idle;
}

void MergeSwitchBlockNode::activate(BlockMode new_mode) {
    auto& node = *this;
    node.mode = new_mode;
    train = nullptr;
    waiting_previous = nullptr;
    reserved_previous = nullptr;
    first_entry_trigger_point = node.build_previous_connection_trigger_point(switch_track, 0, this, SWITCH_TRIGGER_DISTANCE);
    second_entry_trigger_point = node.build_previous_connection_trigger_point(switch_track, 1, this, SWITCH_TRIGGER_DISTANCE);
    exit_trigger_point = node.build_next_connection_trigger_point(switch_track, 0, this, SWITCH_TRIGGER_DISTANCE);
    reserved_previous = nullptr;
    waiting_previous = nullptr;
    train = nullptr;
    node.state = node.mode == BlockMode::full_manual ? BlockState::full_manual_mode : BlockState::idle;
}

bool MergeSwitchBlockNode::request_enter_from_previous(NLTrain* entering_train, BlockVisits& visits, BlockNode* previous, bool query_only) {
    auto& node = *this;
    ASSERT(entering_train != nullptr);
    if (!visit_once(visits, &node, block_visit_tag<BlockVisitTag::merge_switch_enter_from_previous>())) {
        return false;
    }
    auto index = std::int32_t{-1};
    for (auto position = std::size_t{0}; position < node.prev_nodes.size(); ++position) {
        if (node.prev_nodes[position] == previous) {
            index = static_cast<std::int32_t>(position);
            break;
        }
    }
    ASSERT(index != -1);
    auto const mode = node.mode;
    if (mode == BlockMode::manual) {
        if (node.state != BlockState::idle || switch_track->state != index) {
            return false;
        }
        if (query_only) {
            return node.request_next_enter(entering_train, visits, true);
        }
        if (!node.request_next_enter(entering_train, visits, false)) {
            return false;
        }
        reserved_previous = previous;
        train = entering_train;
        node.state = BlockState::approaching_forward;
        return true;
    }
    if (mode != BlockMode::automatic) {
        return false;
    }
    auto const state = node.state;
    if (state != BlockState::idle && (state != BlockState::reserved || reserved_previous != previous)) {
        if (!query_only && waiting_previous == nullptr) {
            waiting_previous = previous;
        }
        return false;
    }
    if (query_only) {
        return node.request_next_enter(entering_train, visits, true);
    }
    if (reserved_previous == nullptr) {
        reserved_previous = previous;
        node.state = BlockState::reserved;
    }
    if (switch_track->state != index) {
        switch_track->request_selected_state(index);
        return false;
    }
    if (!node.request_next_enter(entering_train, visits, false)) {
        return false;
    }
    train = entering_train;
    node.state = BlockState::approaching_forward;
    return true;
}

bool MergeSwitchBlockNode::request_enter_from_next(NLTrain* entering_train, BlockVisits& visits, BlockNode*, bool query_only) {
    auto& node = *this;
    if (!visit_once(visits, &node, block_visit_tag<BlockVisitTag::merge_switch_enter_from_next>())) {
        return false;
    }
    if (node.mode != BlockMode::manual || node.state != BlockState::idle) {
        return false;
    }
    auto const entered = node.request_prev_enter(entering_train, visits, query_only);
    if (!entered || query_only) {
        return entered;
    }
    train = entering_train;
    node.state = BlockState::approaching_backward;
    return true;
}

bool MergeSwitchBlockNode::request_prev_enter(NLTrain* entering_train, BlockVisits& visits, bool query_only) {
    auto& node = *this;
    if (!visit_once(visits, &node, block_visit_tag<BlockVisitTag::merge_switch_prev_enter>())) {
        return false;
    }
    ASSERT(entering_train != nullptr);
    if (node.mode != BlockMode::manual) {
        return false;
    }
    auto const switch_state = switch_track->state;
    if (switch_state == -1) {
        return false;
    }
    ASSERT_VECTOR_INDEX(static_cast<std::size_t>(switch_state), node.prev_nodes.size());
    auto* previous = node.prev_nodes[switch_state];
    if (previous == nullptr) {
        return false;
    }
    return previous->request_enter_from_next(entering_train, visits, &node, query_only);
}

bool MergeSwitchBlockNode::triggers_occupied() const {
    return trigger_occupied(exit_trigger_point) || trigger_occupied(first_entry_trigger_point) || trigger_occupied(second_entry_trigger_point);
}

void MergeSwitchBlockNode::train_left(NLTrackTrigger const* trigger, NLTrain* leaving_train) {
    auto& node = *this;
    if (node.state == BlockState::approaching_forward) {
        if (!triggered_by(exit_trigger_point, trigger) || train != leaving_train) {
            return;
        }
        if (node.mode == BlockMode::automatic && waiting_previous != nullptr) {
            node.state = BlockState::reserved;
            reserved_previous = waiting_previous;
            waiting_previous = nullptr;
            return;
        }
        train = nullptr;
        reserved_previous = nullptr;
        node.state = BlockState::idle;
        return;
    }
    if (node.state != BlockState::approaching_backward) {
        return;
    }
    if (!triggered_by(first_entry_trigger_point, trigger) && !triggered_by(second_entry_trigger_point, trigger)) {
        return;
    }
    if (train != leaving_train) {
        return;
    }
    train = nullptr;
    node.state = BlockState::idle;
}

bool BlockSystem::position_in_block(BlockNode const* block, NLTrackPos const& position) const {
    if (track_ranges_contain(block->ranges, position)) {
        return true;
    }
    for (auto const& node : nodes) {
        if (node->extended_block == block && track_ranges_contain(node->extension_ranges, position)) {
            return true;
        }
    }
    return false;
}

bool BlockSystem::train_in_block(BlockNode const* block, TrackRanges const& train_ranges) const {
    if (track_ranges_intersect(block->ranges, train_ranges)) {
        return true;
    }
    for (auto const& node : nodes) {
        if (node->extended_block == block && track_ranges_intersect(node->extension_ranges, train_ranges)) {
            return true;
        }
    }
    return false;
}

SectionBlock const* BlockSystem::find_section_block(std::uint32_t section_identifier) const {
    auto const found = section_blocks.find(section_identifier);
    if (found == section_blocks.end()) {
        return nullptr;
    }
    return &found->second;
}

BlockNode* BlockSystem::block_of_section(std::uint32_t section_identifier) const {
    auto const* section_block = find_section_block(section_identifier);
    return section_block == nullptr ? nullptr : section_block->block;
}

NLSection* BlockSystem::section_by_identifier(std::uint32_t section_identifier) const {
    auto const* section_block = find_section_block(section_identifier);
    return section_block == nullptr ? nullptr : section_block->section;
}

BlockSystem::~BlockSystem() {
    section_blocks.clear();
    for (auto& node : nodes) {
        node.reset();
    }
    nodes.clear();
}

std::int32_t BlockSystem::section_identifier_by_name(std::string const& name) const {
    for (auto const& [identifier, entry] : section_blocks) {
        if (entry.block == nullptr || entry.section == nullptr) {
            continue;
        }
        if (entry.section->section_settings()->name() == name) {
            return entry.section->station_id.value;
        }
    }
    for (auto const& [identifier, entry] : section_blocks) {
        if (entry.block != nullptr || entry.section == nullptr) {
            continue;
        }
        if (entry.section->section_settings()->name() == name) {
            return entry.section->station_id.value;
        }
    }
    return 0;
}

void BlockSystem::clear() {
    section_blocks.clear();
    for (auto& node : nodes) {
        node.reset();
    }
    nodes.clear();
}

SectionBlock* BlockSystem::find_or_insert_section_block(NLSection& section) {
    return &section_blocks[static_cast<std::uint32_t>(section.station_id.value)];
}

BlockNode* BlockSystem::add_node(std::unique_ptr<BlockNode> owned) {
    if (owned == nullptr) {
        return nullptr;
    }
    auto* const node = nodes.emplace_back(std::move(owned)).get();
    auto* const section = node->section;
    if (section == nullptr) {
        return node;
    }
    auto* const entry = find_or_insert_section_block(*section);
    entry->block = node;
    entry->section = section;
    return node;
}

void BlockSystem::register_section(NLSection* section) {
    if (section == nullptr) {
        return;
    }
    auto* const entry = find_or_insert_section_block(*section);
    if (entry->section != nullptr) {
        return;
    }
    ASSERT(entry->block == nullptr);
    entry->section = section;
}

namespace {
constexpr std::uint32_t MAXIMUM_TRAIN_COUNT = 0x20;

constexpr auto FULL_VALUE = 1.0;

template <typename Compare>
bool brake_position_state(BlockNode* block, NLSection* section, SectionNodeValue* value) {
    if (block != nullptr && block->is_station()) {
        return false;
    }
    value->integer = 0;
    if (section == nullptr) {
        return false;
    }
    if (section->brake == nullptr) {
        return false;
    }
    auto const* const entry = section->most_overlapping_train;
    if (entry == nullptr) {
        return true;
    }
    if (section->settings.type != SectionType::brake) {
        value->integer = 0;
        return true;
    }
    auto const at_center = section->brake_position_at_center;
    auto const brake_position = section->brake_position;
    auto const position = at_center ? entry->center_distance : entry->front_distance;
    value->integer = Compare()(position, brake_position) ? 1 : 0;
    return true;
}

template <typename Compare>
bool lift_position_state(BlockNode* block, NLSection* section, SectionNodeValue* value, double tolerance) {
    if (block != nullptr && block->is_station()) {
        return false;
    }
    value->integer = 0;
    if (section == nullptr) {
        return false;
    }
    auto const* const entry = section->most_overlapping_train;
    if (entry == nullptr) {
        return true;
    }
    auto const center = entry->center_distance;
    auto const slowdown = section->lift_slowdown_position + tolerance;
    value->integer = Compare()(center, slowdown) ? 1 : 0;
    return true;
}

template <typename Compare>
bool trigger_distance_state(BlockNode* block, NLSection* section, SectionNodeValue* value) {
    if (block != nullptr && block->is_station()) {
        return false;
    }
    value->integer = 0;
    if (section == nullptr) {
        return false;
    }
    if (section->lift == nullptr) {
        return false;
    }
    auto const* const entry = section->most_overlapping_train;
    if (entry == nullptr) {
        return true;
    }
    if (section->settings.type != SectionType::lift) {
        value->integer = 0;
        return true;
    }
    value->integer = Compare()(entry->front_distance, section->trigger_distance) ? 1 : 0;
    return true;
}

bool station_query(BlockNode* block, SectionNodeValue* value, StationControlQuery query) {
    if (block == nullptr) {
        return false;
    }
    auto* const machine = block->station();
    if (machine == nullptr) {
        return false;
    }
    value->integer = machine->control_state(query) ? 1 : 0;
    return true;
}

template <typename Action>
std::int32_t scripted_station_action(BlockNode* block, Action action) {
    if (block == nullptr) {
        return 0;
    }
    if (block->is_scripted() == 0) {
        return 0;
    }
    if (!block->is_station()) {
        return 0;
    }
    auto* const machine = const_cast<StationStateMachine*>(block->station());
    if (machine == nullptr) {
        return 0;
    }
    action(machine);
    return 1;
}

std::int32_t station_request(BlockNode* block, StationRequest request) {
    if (block == nullptr) {
        return 0;
    }
    auto* const machine = const_cast<StationStateMachine*>(block->station());
    if (machine == nullptr) {
        return 0;
    }
    return machine->apply_request(request) ? 1 : 0;
}

bool scripted_section(BlockNode* block, NLSection* section) {
    if (block == nullptr) {
        return false;
    }
    auto const scripted = block->is_scripted();
    return scripted != 0 && section != nullptr;
}

bool scripted_transport(BlockNode* block, NLSection* section) {
    if (!scripted_section(block, section)) {
        return false;
    }
    if (section->transport == nullptr) {
        return false;
    }
    return section->lift == nullptr;
}
}

bool BlockSystem::section_node_state(std::uint32_t section_identifier, SectionNodeKey key, SectionNodeValue* value) {
    auto const* const entry = find_section_block(section_identifier);
    if (entry == nullptr) {
        return false;
    }
    auto* const block = entry->block;
    auto* const section = entry->section;
    switch (key) {
        case SectionNodeKey::station_is_waiting_for_clear_block: {
            if (block == nullptr || !block->is_station()) {
                return false;
            }
            auto* const machine = block->station();
            if (machine == nullptr) {
                return false;
            }
            value->integer = machine->is_waiting_for_clear_block() ? 1 : 0;
            return true;
        }
        case SectionNodeKey::station_is_waiting_for_advance: {
            if (block == nullptr || !block->is_station()) {
                return false;
            }
            auto* const machine = block->station();
            if (machine == nullptr) {
                return false;
            }
            value->integer = machine->is_waiting_for_advance() ? 1 : 0;
            return true;
        }
        case SectionNodeKey::train_on_section_index: {
            if (section == nullptr) {
                value->integer = -1;
                return true;
            }
            auto const* const entry_on_section = section->most_overlapping_train;
            if (entry_on_section == nullptr) {
                value->integer = -1;
                return true;
            }
            value->integer = entry_on_section->train->index;
            return true;
        }
        case SectionNodeKey::is_train_before_brake_trigger:
            return brake_position_state<std::less<double>>(block, section, value);
        case SectionNodeKey::is_train_behind_brake_trigger:
            return brake_position_state<std::greater_equal<double>>(block, section, value);
        case SectionNodeKey::brake_complete_stop: {
            if (block == nullptr) {
                if (section == nullptr) {
                    return false;
                }
            } else if (block->is_station() || section == nullptr) {
                return false;
            }
            if (section->brake == nullptr) {
                return false;
            }
            value->integer = section->settings.complete_stop;
            return true;
        }
        case SectionNodeKey::brake_wait_time: {
            value->real = 0;
            if (section == nullptr) {
                return false;
            }
            if (section->brake == nullptr) {
                return false;
            }
            value->real = section->settings.wait_time;
            return true;
        }
        case SectionNodeKey::is_station: {
            value->integer = 0;
            if (block == nullptr) {
                return true;
            }
            auto* const machine = block->station();
            if (machine == nullptr) {
                return true;
            }
            value->integer = 1;
            return true;
        }
        case SectionNodeKey::is_train_front_within_distance_of_section_end: {
            auto const requested = value->real;
            value->real = 0;
            if (section == nullptr) {
                return false;
            }
            auto const* const entry_on_section = section->most_overlapping_train;
            if (entry_on_section == nullptr) {
                return true;
            }
            auto const remaining = std::fmax(requested, 0.0);
            auto const limit = section->length - remaining;
            value->real = entry_on_section->front_distance >= limit ? FULL_VALUE : 0.0;
            return true;
        }
        case SectionNodeKey::is_train_rear_within_distance_of_section_start: {
            auto const requested = value->real;
            value->real = 0;
            if (section == nullptr) {
                return false;
            }
            auto const* const entry_on_section = section->most_overlapping_train;
            if (entry_on_section == nullptr) {
                return true;
            }
            auto const limit = std::fmax(requested, 0.0);
            value->real = entry_on_section->rear_distance <= limit ? FULL_VALUE : 0.0;
            return true;
        }
        case SectionNodeKey::trains_on_section_mask: {
            if (section == nullptr || section->train_count == 0) {
                value->integer = 0;
                return true;
            }
            std::uint32_t mask = 0;
            for (std::uint8_t index = 0; index != section->train_count; ++index) {
                auto const train_index = section->trains[index].train->index;
                ASSERT(train_index < MAXIMUM_TRAIN_COUNT);
                mask = (std::uint32_t{1} << train_index) | mask;
            }
            value->integer = static_cast<std::int32_t>(mask);
            return true;
        }
        case SectionNodeKey::is_train_before_section_center:
            return lift_position_state<std::less_equal<double>>(block, section, value, 0.001);
        case SectionNodeKey::is_train_behind_section_center:
            return lift_position_state<std::greater_equal<double>>(block, section, value, -0.001);
        case SectionNodeKey::is_train_before_lift_trigger:
            return trigger_distance_state<std::less<double>>(block, section, value);
        case SectionNodeKey::is_train_behind_lift_trigger:
            return trigger_distance_state<std::greater_equal<double>>(block, section, value);
        case SectionNodeKey::gates_position: {
            value->real = 0;
            if (block == nullptr) {
                return false;
            }
            auto* const machine = block->station();
            if (machine == nullptr || section == nullptr) {
                return false;
            }
            auto const* const gates = section->gates.get();
            if (gates == nullptr) {
                return false;
            }
            value->real = gates->position;
            return true;
        }
        case SectionNodeKey::platform_position: {
            value->real = 0;
            if (block == nullptr) {
                return false;
            }
            auto* const machine = block->station();
            if (machine == nullptr || section == nullptr) {
                return false;
            }
            auto const* const platform = section->platform.get();
            if (platform == nullptr) {
                return false;
            }
            value->real = platform->position;
            return true;
        }
        case SectionNodeKey::transport_speed: {
            value->real = 0;
            if (section == nullptr) {
                return false;
            }
            auto* const transport = section->transport.get();
            if (transport == nullptr) {
                return false;
            }
            value->real = transport->speed();
            return true;
        }
        case SectionNodeKey::brake_active: {
            value->real = 0;
            if (section == nullptr) {
                return false;
            }
            auto const* const brake = section->brake.get();
            if (brake == nullptr) {
                return false;
            }
            if (!brake->active) {
                return true;
            }
            value->real = FULL_VALUE;
            return true;
        }
        case SectionNodeKey::lift_speed: {
            value->real = 0;
            if (section == nullptr) {
                return false;
            }
            auto* const lift = section->lift.get();
            if (lift == nullptr) {
                return false;
            }
            value->real = lift->speed();
            return true;
        }
        case SectionNodeKey::has_lift: {
            value->integer = 0;
            if (section == nullptr) {
                return true;
            }
            if (section->lift == nullptr) {
                return true;
            }
            value->integer = 1;
            return true;
        }
        case SectionNodeKey::station_manual_dispatch: {
            if (block == nullptr) {
                return false;
            }
            auto* const machine = block->station();
            if (machine == nullptr) {
                return false;
            }
            value->integer = machine->automatic_dispatch ? 0 : 1;
            return true;
        }
        case SectionNodeKey::dispatch_enabled:
            return station_query(block, value, StationControlQuery::dispatch_enabled);
        case SectionNodeKey::harness_open_enabled:
            return station_query(block, value, StationControlQuery::harness_open_enabled);
        case SectionNodeKey::harness_close_enabled:
            return station_query(block, value, StationControlQuery::harness_close_enabled);
        case SectionNodeKey::gates_open_enabled:
            return station_query(block, value, StationControlQuery::gates_open_enabled);
        case SectionNodeKey::gates_close_enabled:
            return station_query(block, value, StationControlQuery::gates_close_enabled);
        case SectionNodeKey::platform_engage_enabled:
            return station_query(block, value, StationControlQuery::platform_engage_enabled);
        case SectionNodeKey::platform_disengage_enabled:
            return station_query(block, value, StationControlQuery::platform_disengage_enabled);
        case SectionNodeKey::flyer_car_unlock_enabled:
            return station_query(block, value, StationControlQuery::flyer_car_unlock_enabled);
        case SectionNodeKey::flyer_car_lock_enabled:
            return station_query(block, value, StationControlQuery::flyer_car_lock_enabled);
        case SectionNodeKey::harness_open_active:
            return station_query(block, value, StationControlQuery::harness_open_active);
        case SectionNodeKey::harness_close_active:
            return station_query(block, value, StationControlQuery::harness_close_active);
        case SectionNodeKey::gates_open_active:
            return station_query(block, value, StationControlQuery::gates_open_active);
        case SectionNodeKey::gates_close_active:
            return station_query(block, value, StationControlQuery::gates_close_active);
        case SectionNodeKey::platform_engage_active:
            return station_query(block, value, StationControlQuery::platform_engage_active);
        case SectionNodeKey::platform_disengage_active:
            return station_query(block, value, StationControlQuery::platform_disengage_active);
        case SectionNodeKey::flyer_car_lock_active:
            return station_query(block, value, StationControlQuery::flyer_car_lock_active);
        case SectionNodeKey::flyer_car_unlock_active:
            return station_query(block, value, StationControlQuery::flyer_car_unlock_active);
        default:
            return false;
    }
}

std::int32_t BlockSystem::set_section_node_state(std::uint32_t section_identifier, SectionNodeKey key, std::int32_t value) {
    auto const* const entry = find_section_block(section_identifier);
    if (entry == nullptr) {
        return 0;
    }
    auto* const block = entry->block;
    auto* const section = entry->section;
    switch (key) {
        case SectionNodeKey::station_set_next_block_clear:
            return scripted_station_action(block, [](StationStateMachine* machine) { machine->clear_block_found(); });
        case SectionNodeKey::station_set_next_block_occupied:
            return scripted_station_action(block, [](StationStateMachine* machine) { machine->return_to_waiting_for_clear_block(); });
        case SectionNodeKey::station_leaving: {
            auto const done = scripted_station_action(block, [](StationStateMachine* machine) { machine->release_train(); });
            if (done == 0) {
                return 0;
            }
            block->state = BlockState::scripted;
            return 1;
        }
        case SectionNodeKey::brake_off:
        case SectionNodeKey::brake_on:
        case SectionNodeKey::brake_trim: {
            if (!scripted_section(block, section)) {
                return 0;
            }
            if (section->brake == nullptr) {
                return 0;
            }
            section->brake_command = key == SectionNodeKey::brake_off  ? BrakeCommand::open
                                     : key == SectionNodeKey::brake_on ? BrakeCommand::closed
                                                                       : BrakeCommand::trim_behind_position;
            return 1;
        }
        case SectionNodeKey::transport_off: {
            if (!scripted_transport(block, section)) {
                return 0;
            }
            section->transport_command = TransportCommand::off;
            return 1;
        }
        case SectionNodeKey::transport_standard_forward: {
            if (!scripted_transport(block, section)) {
                return 0;
            }
            auto const deceleration = section->settings.transport_deceleration;
            section->transport_command = TransportCommand::run;
            section->transport_speed = section->settings.transport_speed;
            section->transport_acceleration = section->settings.transport_acceleration;
            section->transport_deceleration = deceleration;
            return 1;
        }
        case SectionNodeKey::transport_standard_backward: {
            if (!scripted_transport(block, section)) {
                return 0;
            }
            auto const speed = -section->settings.transport_speed;
            section->transport_command = TransportCommand::run;
            section->transport_speed = speed;
            section->transport_acceleration = section->settings.transport_acceleration;
            section->transport_deceleration = section->settings.transport_deceleration;
            return 1;
        }
        case SectionNodeKey::transport_standard_forward_depending_on_brake: {
            if (!scripted_transport(block, section)) {
                return 0;
            }
            if (section->brake == nullptr) {
                return 0;
            }
            auto const deceleration = section->settings.transport_deceleration;
            section->transport_command = TransportCommand::run_while_brake_open;
            section->transport_speed = section->settings.transport_speed;
            section->transport_acceleration = section->settings.transport_acceleration;
            section->transport_deceleration = deceleration;
            return 1;
        }
        case SectionNodeKey::transport_standard_backward_depending_on_brake: {
            if (!scripted_transport(block, section)) {
                return 0;
            }
            if (section->brake == nullptr) {
                return 0;
            }
            auto const speed = -section->settings.transport_speed;
            section->transport_command = TransportCommand::run_while_brake_open;
            section->transport_speed = speed;
            section->transport_acceleration = section->settings.transport_acceleration;
            section->transport_deceleration = section->settings.transport_deceleration;
            return 1;
        }
        case SectionNodeKey::transport_launch_forward: {
            if (!scripted_transport(block, section)) {
                return 0;
            }
            if (!section->settings.brake_opened_by_transport) {
                return 0;
            }
            auto const deceleration = section->settings.transport_deceleration;
            section->transport_command = TransportCommand::run;
            section->transport_speed = section->settings.launch_speed;
            section->transport_acceleration = section->settings.launch_acceleration;
            section->transport_deceleration = deceleration;
            return 1;
        }
        case SectionNodeKey::transport_launch_backward: {
            if (!scripted_transport(block, section)) {
                return 0;
            }
            if (!section->settings.brake_opened_by_transport) {
                return 0;
            }
            auto const deceleration = section->settings.transport_deceleration;
            auto const speed = -section->settings.launch_speed;
            auto const acceleration = section->settings.launch_acceleration;
            section->transport_command = TransportCommand::run;
            section->transport_speed = speed;
            section->transport_acceleration = acceleration;
            section->transport_deceleration = deceleration;
            return 1;
        }
        case SectionNodeKey::station_entering: {
            if (!scripted_section(block, section)) {
                return 0;
            }
            if (block->is_station()) {
                return 0;
            }
            auto* const machine = const_cast<StationStateMachine*>(block->station());
            if (machine == nullptr) {
                return 0;
            }
            auto* const entry_on_section = section->most_overlapping_train;
            if (entry_on_section == nullptr) {
                return 0;
            }
            if (entry_on_section->train->velocity >= 0.0) {
                machine->enter_forward(entry_on_section);
            } else {
                machine->enter_backward(entry_on_section);
            }
            block->state = BlockState::station;
            return 1;
        }
        case SectionNodeKey::lift_forward:
        case SectionNodeKey::lift_backward:
        case SectionNodeKey::lift_off:
        case SectionNodeKey::lift_forward_idle: {
            if (!scripted_section(block, section)) {
                return 0;
            }
            if (section->lift == nullptr) {
                return 0;
            }
            if (key == SectionNodeKey::lift_forward) {
                section->lift_command = LiftCommand::forward;
            } else if (key == SectionNodeKey::lift_backward) {
                section->lift_command = LiftCommand::backward;
            } else if (key == SectionNodeKey::lift_off) {
                section->lift_command = LiftCommand::none;
            } else {
                section->lift_command = LiftCommand::creep_forward;
            }
            section->coupled_lift = nullptr;
            return 1;
        }
        case SectionNodeKey::station_manual_dispatch: {
            if (block == nullptr) {
                return 0;
            }
            auto* const machine = const_cast<StationStateMachine*>(block->station());
            if (machine == nullptr) {
                return 0;
            }
            machine->apply_request(value == 0 ? StationRequest::automatic_dispatch : StationRequest::manual_dispatch);
            return 1;
        }
        case SectionNodeKey::station_dispatch:
            return station_request(block, StationRequest::dispatch);
        case SectionNodeKey::station_unlock_flyer_car:
            return station_request(block, StationRequest::unlock_flyer_car);
        case SectionNodeKey::station_lock_flyer_car:
            return station_request(block, StationRequest::lock_flyer_car);
        case SectionNodeKey::station_open_gates:
            return station_request(block, StationRequest::open_gates);
        case SectionNodeKey::station_close_gates:
            return station_request(block, StationRequest::close_gates);
        case SectionNodeKey::station_engage_platform:
            return station_request(block, StationRequest::engage_platform);
        case SectionNodeKey::station_disengage_platform:
            return station_request(block, StationRequest::disengage_platform);
        case SectionNodeKey::station_open_harness:
            return station_request(block, StationRequest::open_harness);
        case SectionNodeKey::station_close_harness:
            return station_request(block, StationRequest::close_harness);
        default:
            return 0;
    }
}
}
