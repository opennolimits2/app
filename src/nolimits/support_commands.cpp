#include "nolimits/commands/change_beam_start_or_end_node_command.hpp"

#include "engine/allege.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/modify_beam_node_rel_pos_command.hpp"
#include "nolimits/commands/move_support_beam_node_between_beams_command.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_handle.hpp"
#include "nolimits/supports.hpp"

#include <cstdint>
#include <utility>

namespace nolimits {
namespace {
constexpr std::uint32_t BEAM_CHANGES = 0x4000;
}

bool MoveSupportBeamNodeBetweenBeamsCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    ASSERT(supports != nullptr);
    ASSERT(node.type == SupportHandleType::beam_node);
    auto* const source = supports->checked_beam(node.index);
    auto* const target = supports->checked_beam(new_beam_index);
    auto pending = source->remove_beam_node_at(node.sub_index);
    target->insert_beam_node(static_cast<std::int32_t>(target->beam_nodes.size()), std::move(pending));
    std::uint32_t const changes = BEAM_CHANGES;
    coaster->add_changes(changes);
    return true;
}

void MoveSupportBeamNodeBetweenBeamsCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    ASSERT(supports != nullptr);
    ASSERT(node.type == SupportHandleType::beam_node);
    auto* const original = supports->checked_beam(node.index);
    auto* const moved_to = supports->checked_beam(new_beam_index);
    auto const node_count = static_cast<std::int32_t>(moved_to->beam_nodes.size());
    ASSERT(node_count > 0);
    auto pending = moved_to->remove_beam_node_at(node_count - 1);
    ASSERT(node.type == SupportHandleType::beam_node);
    original->insert_beam_node(node.sub_index, std::move(pending));
    std::uint32_t const changes = BEAM_CHANGES;
    coaster->add_changes(changes);
}

bool ModifyBeamNodeRelPosCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    ASSERT(supports != nullptr);
    auto* const beam_node = supports->resolve_beam_node(node);
    ASSERT(beam_node != nullptr);
    auto const previous = beam_node->relative_position;
    previous_relative_position = previous;
    auto const requested = relative_position;
    if (previous != requested) {
        beam_node->set_relative_position(requested);
        std::uint32_t const changes = BEAM_CHANGES;
        coaster->add_changes(changes);
    }
    return previous != requested;
}

void ModifyBeamNodeRelPosCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    ASSERT(supports != nullptr);
    auto* const beam_node = supports->resolve_beam_node(node);
    ASSERT(beam_node != nullptr);
    beam_node->set_relative_position(previous_relative_position);
    std::uint32_t const changes = BEAM_CHANGES;
    coaster->add_changes(changes);
}

bool ChangeBeamStartOrEndNodeCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    auto* const new_support = supports->resolve_support(new_node);
    ASSERT(new_support != nullptr);
    auto* const replacement = const_cast<SupportNode*>(new_support->query_as_node());
    ASSERT(replacement != nullptr);
    auto* const beam = supports->checked_beam(beam_index);
    auto** const slot = at_end ? &beam->end_node : &beam->start_node;
    previous_node = supports->to_handle(*slot);
    *slot = replacement;
    std::uint32_t const changes = BEAM_CHANGES;
    coaster->add_changes(changes);
    return true;
}

void ChangeBeamStartOrEndNodeCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    auto* const old_support = supports->resolve_support(previous_node);
    ASSERT(old_support != nullptr);
    auto* const original = const_cast<SupportNode*>(old_support->query_as_node());
    ASSERT(original != nullptr);
    auto* const beam = supports->checked_beam(beam_index);
    auto** const slot = at_end ? &beam->end_node : &beam->start_node;
    *slot = original;
    std::uint32_t const changes = BEAM_CHANGES;
    coaster->add_changes(changes);
}
}
