#include "nolimits/transfer_block_node.hpp"

#include "engine/allege.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/brake_block_node.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/train.hpp"
#include "nolimits/transfer_table_special_track.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
void TransferBlockNode::activate(BlockMode new_mode) {
    drop_phase = DropPhase::deciding;
    drop_cycle = false;
    drop_phase_time = 0;
    exit_block_reserved = false;
    if (section != nullptr) {
        auto const entry = transfer_table->entry_state();
        auto const exit = transfer_table->exit_state();
        if (entry != exit && (exit | entry) >= 0) {
            drop_cycle = true;
        }
    }
    BrakeBlockNode::activate(new_mode);
}

void TransferBlockNode::deactivate() {
    BrakeBlockNode::deactivate();
    drop_cycle = false;
    exit_block_reserved = false;
}

void TransferBlockNode::cancel_exit_reservation() {
    if (!exit_block_reserved) {
        return;
    }
    exit_block_reserved = false;
    auto const exit = transfer_table->exit_state();
    auto& node = *this;
    if (exit < 0 || static_cast<std::size_t>(exit) >= node.next_nodes.size()) {
        return;
    }
    auto* next = node.next_nodes[exit];
    if (next == nullptr) {
        return;
    }
    BlockVisits visits = {BlockVisit{.node = &node}};
    next->cancel_approach(visits, &node);
}

void TransferBlockNode::set_mode(BlockMode new_mode) {
    BrakeBlockNode::set_mode(new_mode);
    drop_phase = DropPhase::deciding;
    drop_phase_time = 0;
    cancel_exit_reservation();
}

void TransferBlockNode::update(float time_step) {
    BrakeBlockNode::update(time_step);
    auto& node = *this;
    if (node.mode == BlockMode::manual) {
        if (!drop_cycle || node.section == nullptr) {
            return;
        }
        auto const* overlapping = node.section->most_overlapping_train;
        if (node.state == BlockState::leaving_forward || node.state == BlockState::leaving_backward) {
            if (overlapping == nullptr || !overlapping->train->lashed_to_track) {
                return;
            }
            overlapping->train->control(TrainControl::unlash_from_track, 0.0);
            return;
        }
        if (node.state != BlockState::waiting_for_clear_block || overlapping == nullptr || overlapping->train->lashed_to_track) {
            return;
        }
        overlapping->train->control(TrainControl::lash_to_track, 0.0);
        return;
    }
    if (node.mode != BlockMode::automatic || !drop_cycle) {
        return;
    }
    auto const* section = node.section;
    if (section == nullptr) {
        return;
    }
    auto const entry = transfer_table->entry_state();
    auto const exit = transfer_table->exit_state();
    ASSERT(entry != exit && (exit | entry) >= 0);
    auto const* overlapping = section->most_overlapping_train;
    switch (drop_phase) {
    case DropPhase::deciding: {
        auto const state = transfer_table->state;
        if (state == -1 || state != transfer_table->target_state) {
            break;
        }
        if (state == entry) {
            drop_phase = DropPhase::waiting_for_train;
        } else if (state == exit) {
            drop_phase = DropPhase::releasing_train;
        } else {
            drop_phase = DropPhase::recovering;
        }
        break;
    }
    case DropPhase::waiting_for_train: {
        if (overlapping == nullptr) {
            break;
        }
        auto* train = overlapping->train;
        if (!train->at_standstill() || !transfer_table->state_selected() || node.state != BlockState::waiting_for_clear_block) {
            break;
        }
        train->control(TrainControl::lash_to_track, 0.0);
        drop_phase = DropPhase::waiting_for_exit_block;
        drop_phase_time = 0;
        break;
    }
    case DropPhase::releasing_train: {
        if (overlapping != nullptr || !transfer_table->state_selected() || static_cast<std::size_t>(exit) >= node.next_nodes.size()) {
            break;
        }
        auto const* next = node.next_block();
        if (next != nullptr) {
            auto const next_holds_train = BlockState::passing_backward_to_trigger <= next->state && next->state <= BlockState::wait_time_pause;
            if (!next_holds_train && next->state != BlockState::leaving_forward && next->train_count != 0) {
                break;
            }
        }
        exit_block_reserved = false;
        drop_phase = DropPhase::returning_to_entry;
        transfer_table->set_state(entry, false);
        break;
    }
    case DropPhase::recovering: {
        if (overlapping == nullptr) {
            if (!transfer_table->state_selected()) {
                break;
            }
            drop_phase = DropPhase::returning_to_entry;
            transfer_table->set_state(entry, false);
            break;
        }
        auto* train = overlapping->train;
        if (!train->at_standstill() || !transfer_table->state_selected()) {
            break;
        }
        train->control(TrainControl::lash_to_track, 0.0);
        drop_phase = DropPhase::returning_to_entry;
        break;
    }
    case DropPhase::waiting_for_exit_block:
        break;
    case DropPhase::waiting_before_drop:
        drop_phase_time = drop_phase_time + time_step;
        if (!(transfer_table->wait_before_drop <= static_cast<double>(drop_phase_time)) || !transfer_table->state_selected()) {
            break;
        }
        drop_phase = DropPhase::dropping;
        transfer_table->set_state(exit, false);
        break;
    case DropPhase::dropping:
        if (transfer_table->state != exit) {
            break;
        }
        drop_phase = DropPhase::waiting_after_drop;
        drop_phase_time = 0;
        break;
    case DropPhase::waiting_after_drop:
        drop_phase_time = drop_phase_time + time_step;
        if (!(transfer_table->wait_after_drop <= static_cast<double>(drop_phase_time))) {
            break;
        }
        if (overlapping != nullptr) {
            overlapping->train->control(TrainControl::unlash_from_track, 0.0);
        }
        drop_phase = DropPhase::releasing_train;
        break;
    case DropPhase::returning_to_entry:
        if (transfer_table->state != entry) {
            break;
        }
        drop_phase = DropPhase::waiting_for_train;
        break;
    default:
        break;
    }
    auto const phase = static_cast<std::int32_t>(drop_phase);
    if (reported_drop_phase != phase) {
        reported_drop_phase = phase;
    }
}

void TransferBlockNode::extend_block(BlockNode* target, BlockNode const* origin, BlockNode const* caller) {
    extend_transfer_block(transfer_table, target, origin, caller);
}

void TransferBlockNode::reset_ranges(double first_train_length) {
    auto& node = *this;
    BlockNode::reset_ranges(first_train_length);
    if (node.section != nullptr) {
        return;
    }
    node.add_transfer_table_range(transfer_table);
}

void TransferBlockNode::propagate_block_extension() {
    auto& node = *this;
    if (node.section == nullptr) {
        return;
    }
    node.propagate_transfer_extension(transfer_table);
}

BlockNode* TransferBlockNode::find_next_block(BlockVisits& visits, BlockNode* origin) const {
    auto const state = transfer_table->state;
    if (state == -1) {
        return nullptr;
    }
    ASSERT_VECTOR_INDEX(static_cast<std::size_t>(state), next_nodes.size());
    auto* next = next_nodes[state];
    if (next == nullptr || next->has_block) {
        return next;
    }
    if (!visit_once(visits, next, 0)) {
        return nullptr;
    }
    return next->find_next_block(visits, origin);
}

TransferBlockNode::TransferBlockNode(NLSection* new_section, TransferTableSpecialTrack* new_transfer_table, NLCoaster* new_coaster)
    : BrakeBlockNode(new_section, nullptr, new_transfer_table, new_coaster), transfer_table(new_transfer_table) {
}
}
