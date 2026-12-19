#include "nolimits/block_system.hpp"

#include "engine/allege.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/branch_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/fork_switch_block_node.hpp"
#include "nolimits/merge_switch_block_node.hpp"
#include "nolimits/no_block_block_node.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/special_track_connection_access.hpp"
#include "nolimits/storage_block_node.hpp"
#include "nolimits/switch_track_fork_special_track.hpp"
#include "nolimits/switch_track_merge_special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_handle.hpp"
#include "nolimits/track_range.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_listener.hpp"
#include "nolimits/track_trigger_point.hpp"
#include "nolimits/train.hpp"
#include "nolimits/transfer_table_special_track.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace nolimits {
BlockNode::~BlockNode() = default;

bool BlockNode::supports_manual_advance_forward() const {
    if (dynamic_cast<StorageBlockNode const*>(this) != nullptr && !section->settings.transport_enabled) {
        return false;
    }
    return !next_nodes.empty();
}

bool BlockNode::supports_manual_advance_backward() {
    auto const* const owning_section = section;
    if (owning_section == nullptr || !owning_section->settings.transport_enabled) {
        return false;
    }
    if (dynamic_cast<StorageBlockNode const*>(this) != nullptr && !prev_nodes.empty()) {
        return true;
    }
    if (owning_section->settings.type == SectionType::lift) {
        return false;
    }
    std::vector<BlockNode*> visited;
    return reaches_transport_enabled_storage(visited);
}

bool BlockNode::reaches_transport_enabled_storage(std::vector<BlockNode*>& visited) {
    for (auto* const position : visited) {
        if (position == this) {
            return false;
        }
    }
    visited.push_back(this);
    auto const count = prev_nodes.size();
    auto found = false;
    for (std::size_t index = 0; index != count; ++index) {
        ASSERT_VECTOR_INDEX(index, prev_nodes.size());
        auto* const previous = prev_nodes[index];
        if (previous == nullptr) {
            continue;
        }
        if (dynamic_cast<MergeSwitchBlockNode*>(previous) != nullptr || dynamic_cast<ForkSwitchBlockNode*>(previous) != nullptr ||
            dynamic_cast<NoBlockBlockNode*>(previous) != nullptr) {
            if (previous->reaches_transport_enabled_storage(visited)) {
                found = true;
                break;
            }
            continue;
        }
        if (dynamic_cast<StorageBlockNode*>(previous) != nullptr && previous->section->settings.transport_enabled) {
            found = true;
            break;
        }
    }
    visited.pop_back();
    return found;
}

namespace {
constexpr std::int32_t MAXIMUM_TRAIN_COUNT = 32;
}

void BlockNode::activate(BlockMode new_mode) {
    mode = new_mode;
}

void BlockNode::update(float) {
}

void BlockNode::set_mode(BlockMode new_mode) {
    mode = new_mode;
}

void BlockNode::deactivate() {
    mode = BlockMode::off;
}

void BlockNode::mark_train(std::int32_t train_index) {
    ASSERT(train_index >= 0 && train_index < MAXIMUM_TRAIN_COUNT);
    auto train_bit = std::uint32_t{1} << train_index;
    if ((train_mask & train_bit) != 0) {
        return;
    }
    train_mask |= train_bit;
    ++train_count;
}

void BlockNode::extend_block(BlockNode* target, BlockNode const* origin, BlockNode const* caller) {
    extended_block = target;
    extension_ranges = extendable_ranges;
    if (origin == this || caller == this || has_block) {
        return;
    }
    for (auto* previous : prev_nodes) {
        if (previous != nullptr) {
            previous->extend_block(target, origin, this);
        }
    }
}

void BlockNode::propagate_block_extension() {
    if (!has_block) {
        return;
    }
    for (auto* previous : prev_nodes) {
        if (previous != nullptr) {
            previous->extend_block(this, this, this);
        }
    }
}

namespace {
TrackRange make_track_range(Track const& track, double start, double end, bool over_end) {
    return {.range_start = {.value = start}, .range_end = {.value = end}, .track = track, .range_over_end = over_end};
}

double extension_length(NLSection const& section, double first_train_length, double covered_length) {
    auto const missing = std::max(first_train_length + 5.0 - covered_length, 0.0);
    auto const extendable = std::max(section.settings.extra_block_length, 0.0);
    return extendable < missing ? missing : extendable;
}
}

bool BlockNode::has_single_next() const {
    return next_nodes.size() == 1;
}

bool BlockNode::has_single_previous() const {
    return prev_nodes.size() == 1;
}

bool BlockNode::shares_track(Track const& track) const {
    if (!has_block || section == nullptr) {
        return false;
    }
    return section->track()->base_track == track.base_track;
}

std::optional<bool> BlockNode::isolated_ahead() const {
    if (next_nodes.empty()) {
        return true;
    }
    auto const* slow = next_nodes[0];
    if (slow->custom_track == nullptr || slow->next_nodes.empty()) {
        return true;
    }
    if (slow->has_block) {
        return std::nullopt;
    }
    auto const* fast = slow->next_nodes[0];
    auto advance_slow = true;
    while (fast->custom_track != nullptr) {
        if (fast->next_nodes.empty()) {
            return false;
        }
        if (fast->has_block) {
            return std::nullopt;
        }
        fast = fast->next_nodes[0];
        if (advance_slow) {
            slow = slow->next_nodes[0];
            if (slow == fast) {
                return false;
            }
        }
        advance_slow = !advance_slow;
    }
    return false;
}

bool BlockNode::blocked_behind() const {
    if (prev_nodes.empty()) {
        return false;
    }
    auto const* slow = prev_nodes[0];
    auto const* fast = slow;
    auto advance_slow = false;
    while (fast->custom_track != nullptr) {
        if (fast->prev_nodes.empty()) {
            return false;
        }
        if (fast->has_block) {
            return true;
        }
        fast = fast->prev_nodes[0];
        if (advance_slow) {
            slow = slow->prev_nodes[0];
            if (slow == fast) {
                return false;
            }
        }
        advance_slow = !advance_slow;
    }
    return false;
}

void BlockNode::reset_track_node_ranges() {
    if (custom_track == nullptr || coaster == nullptr) {
        return;
    }
    auto const isolated = isolated_ahead();
    if (!isolated.has_value() || blocked_behind() || !*isolated) {
        return;
    }
    auto const& coaster = *this->coaster;
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(coaster.custom_track_index(custom_track)));
    ASSERT_VECTOR_INDEX(index, coaster.tracks.size());
    auto const& track = coaster.tracks[index];
    auto const range =
        track.is_closed_circuit() ? make_track_range(track, 0, 0, true) : make_track_range(track, 0, track.upper_step_coord().value, false);
    add_track_range(extendable_ranges, range);
}

void BlockNode::reset_ranges(double first_train_length) {
    ranges.clear();
    extendable_ranges.clear();
    end_position.track.base_track = nullptr;
    if (!has_block || section == nullptr) {
        reset_track_node_ranges();
        return;
    }
    add_track_range(ranges, section->range);
    end_position.assign(section->range.range_end, section->range.track);
    auto const& track = *section->track();
    if (track.custom_track() == nullptr) {
        return;
    }
    auto const start = section->range.range_start.value;
    auto const end = section->range.range_end.value;
    auto const length = track.trace_length(TrackTrace::backbone);
    auto const start_distance = track.trace_distance(TrackTrace::backbone, {.value = start});
    auto const end_distance = track.trace_distance(TrackTrace::backbone, {.value = end});
    auto const upper = track.upper_step_coord().value;
    auto const wraps = end_distance <= start_distance && track.is_closed_circuit();
    auto const section_length = track_distance_ahead(wraps, track.is_closed_circuit(), length, start_distance, end_distance);
    auto extend_to_track_end = true;
    if (has_single_next()) {
        auto* next = next_nodes[0];
        ASSERT(next != nullptr);
        while (!next->has_block && next->special_track == nullptr && next->has_single_next()) {
            next = next->next_nodes[0];
        }
        if (next->shares_track(track)) {
            extend_to_track_end = false;
            auto const next_start = next->section->range.range_start.value;
            auto const next_start_distance = track.trace_distance(TrackTrace::backbone, {.value = next_start});
            auto const gap_wraps = track.is_closed_circuit() && next_start < end;
            auto const gap = track_distance_ahead(gap_wraps, track.is_closed_circuit(), length, end_distance, next_start_distance);
            auto const wanted = extension_length(*section, first_train_length, section_length);
            auto const extension = wanted < gap ? wanted : gap;
            if (!(extension <= 0.0)) {
                auto const position = advance_track_position(track.is_closed_circuit(), false, length, end_distance, extension);
                auto const coord = track.step_coord_from_distance(TrackTrace::backbone, position).value;
                end_position.assign({.value = coord}, track);
                add_track_range(ranges, make_track_range(track, end, coord, track.is_closed_circuit() && coord < end));
            }
        } else if (!track.is_closed_circuit()) {
            extend_to_track_end = false;
            if (next->special_track != nullptr && end < track.upper_step_coord().value) {
                auto const tail = track_distance_ahead(false, false, length, end_distance, length);
                auto const wanted = extension_length(*section, first_train_length, section_length);
                auto const extension = wanted < tail ? wanted : tail;
                if (!(extension <= 0.0)) {
                    auto const position = advance_track_position(false, false, length, end_distance, extension);
                    auto const coord = track.step_coord_from_distance(TrackTrace::backbone, position).value;
                    end_position.assign({.value = coord}, track);
                    add_track_range(ranges, make_track_range(track, end, coord, false));
                }
                if (!(tail - extension <= 0.0)) {
                    auto const position = advance_track_position(false, false, length, end_distance, extension);
                    auto const coord = track.step_coord_from_distance(TrackTrace::backbone, position).value;
                    if (coord < track.upper_step_coord().value) {
                        add_track_range(extendable_ranges, make_track_range(track, coord, track.upper_step_coord().value, false));
                    }
                }
            }
        }
    }
    if (extend_to_track_end && !track.is_closed_circuit() && end < track.upper_step_coord().value) {
        end_position.assign(track.upper_step_coord(), track);
        add_track_range(ranges, make_track_range(track, end, track.upper_step_coord().value, false));
    }
    if (has_single_previous()) {
        auto* first_previous = prev_nodes[0];
        ASSERT(first_previous != nullptr);
        auto* previous = first_previous;
        while (!previous->has_block && previous->special_track == nullptr && previous->has_single_previous()) {
            previous = previous->prev_nodes[0];
        }
        if (previous->shares_track(track)) {
            auto const previous_end = previous->section->range.range_end.value;
            if (previous_end == start) {
                return;
            }
            if (previous_end == 0.0 && start == upper) {
                return;
            }
            auto const previous_start = previous->section->range.range_start.value;
            if (previous_end == upper && start == 0.0) {
                return;
            }
            auto const previous_start_distance = track.trace_distance(TrackTrace::backbone, {.value = previous_start});
            auto const previous_end_distance = track.trace_distance(TrackTrace::backbone, {.value = previous_end});
            auto const gap_wraps = track.is_closed_circuit() && start < previous_end;
            auto const gap = track_distance_ahead(gap_wraps, track.is_closed_circuit(), length, previous_end_distance, start_distance);
            auto const previous_wraps = previous_end_distance <= previous_start_distance && track.is_closed_circuit();
            auto const previous_length =
                track_distance_ahead(previous_wraps, track.is_closed_circuit(), length, previous_start_distance, previous_end_distance);
            auto const wanted = extension_length(*previous->section, first_train_length, previous_length);
            auto const extension = wanted < gap ? wanted : gap;
            auto const remaining = gap - extension;
            if (!(extension >= 0.0) || !(remaining >= 0x1p-22)) {
                return;
            }
            auto const position = advance_track_position(track.is_closed_circuit(), false, length, previous_end_distance, extension);
            auto const coord = track.step_coord_from_distance(TrackTrace::backbone, position).value;
            add_track_range(ranges, make_track_range(track, coord, start, track.is_closed_circuit() && start < coord));
            return;
        }
        if (!track.is_closed_circuit() && previous->special_track == nullptr) {
            return;
        }
    }
    if (track.is_closed_circuit() || start <= 0.0) {
        return;
    }
    add_track_range(ranges, make_track_range(track, 0.0, start, false));
}

void BlockNode::detach_section_trigger_point(engine::IntrusivePointer<TrackTriggerPoint>& point, TrackTriggerListener& listener) {
    if (point == nullptr) {
        return;
    }
    ASSERT(section != nullptr);
    auto const& section_track = section->range.track;
    section_track.remove_track_point(section_track.track_point_index(point.get()));
    point->trigger->erase_last_listener(&listener);
    point.reset();
}

void BlockNode::clear_block_extension() {
    extension_ranges.clear();
    extended_block = nullptr;
}

bool BlockNode::request_enter_from_previous(NLTrain* train, BlockVisits&, BlockNode*, bool) {
    ASSERT(train != nullptr);
    return false;
}

bool BlockNode::request_enter_from_next(NLTrain* train, BlockVisits&, BlockNode*, bool) {
    ASSERT(train != nullptr);
    return false;
}

bool BlockNode::request_next_enter(NLTrain* train, BlockVisits& visits, bool query_only) {
    ASSERT(train != nullptr);
    if (next_nodes.size() > 1) {
        engine::Tools::intern_error("requestNextEnter needs to be overridden for this BlockNode");
    }
    if (next_nodes.size() == 1 && next_nodes[0] != nullptr) {
        return next_nodes[0]->request_enter_from_previous(train, visits, this, query_only);
    }
    if (mode == BlockMode::automatic) {
        coaster->add_error("Deadlock situation detected. A block has no following block.");
    }
    return false;
}

bool BlockNode::request_prev_enter(NLTrain* train, BlockVisits& visits, bool query_only) {
    if (mode != BlockMode::manual) {
        return false;
    }
    ASSERT(train != nullptr);
    if (prev_nodes.size() == 0) {
        return false;
    }
    if (prev_nodes.size() != 1) {
        engine::Tools::intern_error("requestPrevEnter needs to be overridden for this BlockNode");
    }
    if (prev_nodes[0] == nullptr) {
        return false;
    }
    return prev_nodes[0]->request_enter_from_next(train, visits, this, query_only);
}

void BlockNode::cancel_approach(BlockVisits&, BlockNode*) {
}

void BlockNode::register_scripted_state(std::int32_t, char const*, LampState) {
}

void BlockNode::set_scripted_state(std::int32_t) {
}

std::int32_t BlockNode::scripted_state() const {
    return -1;
}

bool BlockNode::is_scripted() const {
    return false;
}

bool BlockNode::triggers_occupied() const {
    return false;
}

void BlockNode::describe_state(std::string* text, LampState* lamp_state) const {
    auto const occupied_trains = train_count;
    auto const describe = [&](char const* description, LampState lamp) {
        if (text != nullptr) {
            text->assign(description);
        }
        *lamp_state = lamp;
    };
    switch (state) {
    case BlockState::no_block:
        return describe("No Block", LampState::off);
    case BlockState::offline:
        return describe("Offline", LampState::off);
    case BlockState::idle:
        return describe("Idle", LampState::off);
    case BlockState::reserved:
        return describe("Reserved", LampState::off);
    case BlockState::approaching_forward:
        return describe("Approaching Fwd", occupied_trains != 0 ? LampState::blinking : LampState::off);
    case BlockState::approaching_backward:
        return describe("Approaching Bwd", occupied_trains != 0 ? LampState::blinking : LampState::off);
    case BlockState::leaving_forward:
        return describe("Leaving Fwd", LampState::lit);
    case BlockState::leaving_forward_to_itself:
        return describe("Leaving Fwd to Ourself", LampState::lit);
    case BlockState::leaving_backward:
        return describe("Leaving Bwd", LampState::lit);
    case BlockState::leaving_backward_to_itself:
        return describe("Leaving Bwd to Ourself", LampState::lit);
    case BlockState::full_manual_mode:
        return describe("Full Manual Mode", LampState::off);
    case BlockState::passing_forward_to_trigger:
        return describe("Passing Fwd to Trigger", LampState::lit);
    case BlockState::passing_backward_to_trigger:
        return describe("Passing Bwd to Trigger", LampState::lit);
    case BlockState::station: {
        if (text != nullptr) {
            if (auto const* const machine = station(); machine != nullptr) {
                machine->describe_state(text);
            }
        }
        *lamp_state = LampState::lit;
        return;
    }
    case BlockState::waiting_for_clear_block:
        return describe("Waiting for Clear Block", LampState::lit);
    case BlockState::waiting_for_advance:
        return describe("Waiting for Advance", LampState::lit);
    case BlockState::complete_stopping:
        return describe("Complete Stopping", LampState::lit);
    case BlockState::wait_time_pause:
        return describe("Wait-Time Pause", LampState::lit);
    case BlockState::pass_through:
        return describe("Pass Through", LampState::lit);
    case BlockState::scripted:
        return describe("Scripted", LampState::off);
    }
    describe("Unknown state", LampState::off);
    ASSERT(false);
}

std::int32_t BlockNode::train_index(std::int32_t occurrence) const {
    auto const first_bit_set = (train_mask & 1u) != 0;
    auto counted = first_bit_set ? 0 : -1;
    if (first_bit_set && occurrence == 0) {
        return 0;
    }
    for (std::int32_t bit = 1; bit < MAXIMUM_TRAIN_COUNT; ++bit) {
        if ((train_mask & (std::uint32_t{1} << bit)) == 0) {
            continue;
        }
        ++counted;
        if (counted == occurrence) {
            return bit;
        }
    }
    ASSERT(false);
}

StationStateMachine const* BlockNode::station() const {
    return nullptr;
}

bool BlockNode::visit_once(BlockVisits& visits, BlockNode* node, std::int32_t tag) {
    for (auto const& existing : visits) {
        if (existing.node == node && existing.track == tag) {
            return false;
        }
    }
    visits.push_back({.node = node, .track = tag});
    return true;
}

BlockNode* BlockNode::find_next_block(BlockVisits& visits, BlockNode* origin) const {
    if (next_nodes.empty()) {
        return nullptr;
    }
    auto* next = next_nodes[0];
    if (next == nullptr || next->has_block) {
        return next;
    }
    if (!visit_once(visits, next, 0)) {
        return nullptr;
    }
    return next->find_next_block(visits, origin);
}

BlockNode* BlockNode::next_block() {
    BlockVisits visits = {BlockVisit{.node = this}};
    return find_next_block(visits, this);
}

void BlockNode::extend_transfer_block(TransferTableSpecialTrack const* transfer_table, BlockNode* target, BlockNode const* origin, BlockNode const* caller) {
    if (section != nullptr) {
        return;
    }
    auto const track = transfer_table->state;
    ASSERT(track >= -1 && static_cast<std::size_t>(track) < prev_nodes.size());
    auto next_track = std::int32_t{-1};
    for (auto index = std::size_t{0}; index < next_nodes.size(); ++index) {
        if (next_nodes[index] == caller) {
            next_track = static_cast<std::int32_t>(index);
            break;
        }
    }
    ASSERT(next_track != -1);
    if (track != next_track) {
        return;
    }
    extended_block = target;
    extension_ranges = extendable_ranges;
    ASSERT_VECTOR_INDEX(static_cast<std::size_t>(track), prev_nodes.size());
    auto* previous = prev_nodes[track];
    if (previous == nullptr) {
        return;
    }
    previous->extend_block(target, origin, this);
}

void BlockNode::add_transfer_table_range(TransferTableSpecialTrack const* transfer_table) {
    auto const branch = transfer_table->table_branch;
    if (branch == -1) {
        return;
    }
    auto const& branch_tracks = transfer_table->branch_tracks;
    ASSERT_VECTOR_INDEX(static_cast<std::size_t>(branch), branch_tracks.size());
    auto* base_track = branch_tracks[branch].get();
    auto const track = Track{.base_track = base_track};
    add_track_range(extendable_ranges, make_track_range(track, 0.0, base_track->upper_step_coord().value, false));
}

void BlockNode::propagate_transfer_extension(TransferTableSpecialTrack const* transfer_table) {
    auto const transfer_state = transfer_table->state;
    if (transfer_state == -1) {
        return;
    }
    ASSERT_VECTOR_INDEX(static_cast<std::size_t>(transfer_state), prev_nodes.size());
    auto* previous = prev_nodes[transfer_state];
    if (previous == nullptr) {
        return;
    }
    previous->extend_block(this, this, this);
}

void BlockNode::cancel_next_approaches(BlockVisits& visits) {
    for (std::int64_t index = 0; index < static_cast<std::int32_t>(next_nodes.size()); ++index) {
        auto* next = next_nodes[index];
        if (next == nullptr || !visit_once(visits, next, 0)) {
            continue;
        }
        next->cancel_approach(visits, this);
    }
}

void BlockNode::add_extension_candidate(std::int32_t candidate) {
    if (candidate == -1) {
        return;
    }
    ASSERT(candidate >= 0 && extendable_ranges.size() > static_cast<std::size_t>(candidate));
    add_track_range(extension_ranges, extendable_ranges[static_cast<std::size_t>(candidate)]);
}

void BlockNode::extend_switch_block(SwitchTrackSpecialTrack* const& switch_track, BlockNode* target, BlockNode const* origin, BlockNode const* caller) {
    if (origin == this || caller == this) {
        return;
    }
    auto const track = switch_track->state;
    ASSERT(static_cast<std::uint32_t>(track + 1) < 3u);
    if (track == -1) {
        return;
    }
    if (switch_track->as_merge_special_track() != nullptr) {
        ASSERT_VECTOR_INDEX(static_cast<std::size_t>(track), prev_nodes.size());
        auto* previous = prev_nodes[track];
        if (previous != nullptr) {
            previous->extend_block(target, origin, this);
        }
    } else {
        if (switch_track->as_fork_special_track() == nullptr) {
            return;
        }
        auto next_track = std::int32_t{-1};
        for (auto index = std::size_t{0}; index < next_nodes.size(); ++index) {
            if (next_nodes[index] == caller) {
                next_track = static_cast<std::int32_t>(index);
                break;
            }
        }
        if (next_track != track) {
            return;
        }
        ASSERT(prev_nodes.size() == 1);
        auto* previous = prev_nodes[0];
        if (previous != nullptr) {
            previous->extend_block(target, origin, this);
        }
    }
    auto const* connected_track = switch_track;
    auto const shared_connection = connected_track->shared_connection_index;
    if (track == 0) {
        auto const connection = connected_track->first_connection_index;
        add_extension_candidate(connected_track->first_branch_index);
        add_extension_candidate(shared_connection);
        add_extension_candidate(connection);
    } else {
        auto const connection = connected_track->second_connection_index;
        add_extension_candidate(connected_track->second_branch_index);
        add_extension_candidate(shared_connection);
        add_extension_candidate(connection);
    }
    if (!extension_ranges.empty()) {
        extended_block = target;
    }
}

void BlockNode::reset_switch_ranges(SwitchTrackSpecialTrack* const& switch_track, double first_train_length) {
    BlockNode::reset_ranges(first_train_length);
    ASSERT(extendable_ranges.empty());
    auto const count = static_cast<std::int32_t>(switch_track->branch_tracks.size());
    for (std::int32_t branch = 0; branch < count; ++branch) {
        auto const index = coaster->branch_track_index(switch_track, branch);
        ASSERT(index != -1);
        auto const& tracks = coaster->tracks;
        auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
        ASSERT_VECTOR_INDEX(position, tracks.size());
        auto const& track = tracks[position];
        add_track_range(extendable_ranges, make_track_range(track, 0.0, track.upper_step_coord().value, false));
    }
    ASSERT(extendable_ranges.size() == static_cast<std::size_t>(static_cast<std::int64_t>(count)));
}

bool BlockNode::state_value(std::int32_t key, std::int32_t* value) {
    auto const value_key = static_cast<BlockNodeValueKey>(key);
    *value = 0;
    if (value_key == BlockNodeValueKey::lamp_state) {
        auto result = LampState::off;
        describe_state(nullptr, &result);
        *value = static_cast<std::int32_t>(result);
        return true;
    }
    if (value_key != BlockNodeValueKey::scripted_flags) {
        return false;
    }
    auto const forward_possible = control_state(static_cast<std::int32_t>(BlockControl::advance_forward_possible)) != 0;
    auto const backward_possible = control_state(static_cast<std::int32_t>(BlockControl::advance_backward_possible)) != 0;
    auto flags = with_flag(ScriptedBlockFlag{}, ScriptedBlockFlag::advance_forward_possible, forward_possible);
    if (backward_possible) {
        flags |= ScriptedBlockFlag::advance_backward_possible;
    }
    *value = static_cast<std::int32_t>(flags);
    return true;
}

bool BlockNode::advance_controls(CombinedAdvance value) {
    auto result = true;
    if (has_flag(value, CombinedAdvance::forward)) {
        result = control_state(static_cast<std::int32_t>(BlockControl::advance_forward)) != 0;
    }
    if (has_flag(value, CombinedAdvance::backward)) {
        auto const backward = control_state(static_cast<std::int32_t>(BlockControl::advance_backward)) != 0;
        result = backward && result;
    }
    return result;
}

bool BlockNode::is_waiting_for_manual_advance(NLTrain const* train) const {
    return mode == BlockMode::manual && state == BlockState::waiting_for_advance && train != nullptr;
}

std::string const* BlockNode::error_message() const {
    return nullptr;
}

bool BlockNode::control_state(std::int32_t) {
    return false;
}

bool BlockNode::apply_control(std::int32_t control, std::uint32_t value) {
    if (static_cast<BlockNodeStateKey>(control) != BlockNodeStateKey::combined_advance) {
        return false;
    }
    return advance_controls(static_cast<CombinedAdvance>(value));
}

std::int32_t BlockNode::station_distance(std::vector<BlockNode*>& visited, bool forward) {
    if (section != nullptr && section->settings.type == SectionType::station) {
        if (!forward) {
            return section->settings.gates_disabled ? 0 : 1;
        }
        if (section->settings.gates_disabled == 0) {
            return 0;
        }
    }
    if (std::find(visited.begin(), visited.end(), this) != visited.end()) {
        return INT32_MAX;
    }
    visited.push_back(this);
    auto const& children = forward ? next_nodes : prev_nodes;
    if (children.empty()) {
        return INT32_MAX;
    }
    auto const saved_size = visited.size();
    auto minimum = INT32_MAX;
    for (auto* const* child = children.data(); child != children.data() + children.size(); ++child) {
        if (*child != nullptr) {
            auto const distance = (*child)->station_distance(visited, forward);
            minimum = distance < minimum ? distance : minimum;
            visited.resize(saved_size);
        }
    }
    if (minimum == INT32_MAX) {
        return INT32_MAX;
    }
    return minimum + 1;
}

BlockNode::BlockNode(NLSection* new_section, CustomTrack const* new_custom_track, NLSpecialTrack const* new_special_track,
                         NLCoaster* new_coaster) {
    section = new_section;
    coaster = new_coaster;
    reports_multiple_trains = true;
    custom_track = new_custom_track;
    special_track = new_special_track;
    has_block = new_section != nullptr;
    end_position.track.base_track = nullptr;
    state = new_section != nullptr ? BlockState::offline : BlockState::no_block;
}

void BlockNode::add_next_node(BlockNode* node) {
    next_nodes.push_back(node);
}

void BlockNode::add_previous_node(BlockNode* node) {
    prev_nodes.push_back(node);
}

std::int32_t BlockNode::forward_station_distance(std::vector<BlockNode*>& visited) {
    return station_distance(visited, true);
}

std::int32_t BlockNode::backward_station_distance(std::vector<BlockNode*>& visited) {
    return station_distance(visited, false);
}

std::int32_t BlockNode::station_order(std::vector<BlockNode*>& visited, std::int32_t count, bool forward) {
    visited.clear();
    auto const distance = forward ? forward_station_distance(visited) : backward_station_distance(visited);
    if (section == nullptr) {
        return distance;
    }
    if (section->settings.type != SectionType::storage) {
        return distance;
    }
    if (distance < (count ^ 0x7fffffff)) {
        return distance + count;
    }
    return 0x7fffffff;
}

engine::IntrusivePointer<TrackTriggerPoint> BlockNode::create_trigger_point(double position) {
    return engine::IntrusivePointer<TrackTriggerPoint>(new TrackTriggerPoint(position, TriggerType::none));
}

std::string const* BlockNode::block_name() const {
    ASSERT(has_block && section != nullptr);
    return &section->section_settings()->section_name;
}

engine::IntrusivePointer<TrackTriggerPoint> BlockNode::build_trigger_point(bool at_section_end, TrackTriggerListener* listener) {
    auto* const section = this->section;
    ASSERT(section != nullptr);
    auto const& range = section->range;
    auto const coord = at_section_end ? range.range_end : range.range_start;
    auto const position = range.track.vertex_span_position_from_step_coord(coord);
    auto point = create_trigger_point(position);
    point->trigger->add_listener(listener);
    range.track.add_track_point(point.get());
    return point;
}

engine::IntrusivePointer<TrackTriggerPoint> BlockNode::build_previous_connection_trigger_point(NLSpecialTrack const* special_track, std::int32_t connection,
                                                                                                TrackTriggerListener* listener, double distance) {
    auto* const base_track = checked_connection(special_track->previous_connections, connection).track;
    if (base_track == nullptr) {
        return {};
    }
    auto const remaining = base_track->trace_length(TrackTrace::backbone) - distance;
    auto const coord = base_track->step_coord_from_distance(TrackTrace::backbone, engine::propagating_maximum(remaining, 0.0), nullptr, nullptr);
    auto const position = base_track->vertex_span_position_from_step_coord(coord);
    auto point = create_trigger_point(position);
    point->attach(base_track, listener);
    return point;
}

engine::IntrusivePointer<TrackTriggerPoint> BlockNode::build_next_connection_trigger_point(NLSpecialTrack const* special_track, std::int32_t connection,
                                                                                            TrackTriggerListener* listener, double distance) {
    auto* const base_track = checked_connection(special_track->next_connections, connection).track;
    if (base_track == nullptr) {
        return {};
    }
    auto const length = base_track->trace_length(TrackTrace::backbone);
    auto const limited = length < distance ? length : distance;
    auto const coord = base_track->step_coord_from_distance(TrackTrace::backbone, limited, nullptr, nullptr);
    auto const position = base_track->vertex_span_position_from_step_coord(coord);
    auto point = create_trigger_point(position);
    point->attach(base_track, listener);
    return point;
}

bool BlockNode::is_station() const {
    return state == BlockState::station;
}
}
