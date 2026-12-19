#include "nolimits/commands/delete_beam_node_command.hpp"

#include "engine/intrusive_pointer.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/add_beam_node_command.hpp"
#include "nolimits/commands/add_footer_node_command.hpp"
#include "nolimits/commands/add_free_node_command.hpp"
#include "nolimits/commands/change_beam_start_or_end_node_command.hpp"
#include "nolimits/commands/modify_beam_node_rel_pos_command.hpp"
#include "nolimits/commands/move_support_beam_node_between_beams_command.hpp"
#include "nolimits/park.hpp"
#include "nolimits/pick_object.hpp"

#include <cstdint>

namespace nolimits {
DeleteBeamNodeCommand::DeleteBeamNodeCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_beam_index, std::int32_t new_node_index)
    : ParkCommand(owner), coaster_index(new_coaster_index), beam_index(new_beam_index), node_index(new_node_index) {
    set_name("Delete Beam Node");
}

DeleteBeamNodeCommand::~DeleteBeamNodeCommand() = default;

void DeleteBeamNodeCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    auto* const beam = supports->checked_beam(beam_index);
    beam->insert_new_beam_node(node_index, 0.5f, BeamNodeType::standard_node);
    as_pick_object(beam->pick_object.get())->restore_pick_memento(memento.get());
    memento.reset();
    coaster->add_supports_changes();
}
}
