#include "nolimits/commands/add_beam_node_command.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/commands/add_footer_node_command.hpp"
#include "nolimits/commands/add_free_node_command.hpp"
#include "nolimits/commands/change_beam_start_or_end_node_command.hpp"
#include "nolimits/commands/modify_beam_node_rel_pos_command.hpp"
#include "nolimits/commands/move_support_beam_node_between_beams_command.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/support_handle.hpp"
#include "nolimits/supports.hpp"

#include <cstdint>

namespace nolimits {
namespace {
char const* beam_node_command_name(BeamNodeType node_type) {
    switch (node_type) {
    case BeamNodeType::standard_node:
        return "Add Beam Node";
    case BeamNodeType::flange:
        return "Add Flange";
    default:
        return "Add Screw";
    }
}
}

AddBeamNodeCommand::AddBeamNodeCommand(Park* owner, std::int32_t new_coaster_index, SupportHandle const* new_handle,
                                           float new_relative_position, BeamNodeType new_node_type)
    : ParkCommand(owner),
      coaster_index(new_coaster_index),
      handle(*new_handle),
      relative_position(new_relative_position),
      node_type(new_node_type) {
    set_name(beam_node_command_name(new_node_type));
}

bool AddBeamNodeCommand::execute(engine::JobState*) {
    inserted_index = -1;
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const beam = coaster->supports->resolve_beam(handle);
    if (beam != nullptr) {
        inserted_index = beam->add_beam_node(relative_position, node_type);
    }
    return inserted_index != -1;
}

void AddBeamNodeCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    coaster->supports->resolve_beam(handle)->delete_beam_node_at(inserted_index);
}

engine::IntrusivePointer<NLCommand> AddBeamNodeCommand::create(Park* park, std::int32_t coaster_index, SupportHandle const* handle, float relative_position,
                                                               BeamNodeType node_type) {
    return engine::IntrusivePointer<NLCommand>{new AddBeamNodeCommand(park, coaster_index, handle, relative_position, node_type)};
}
}
