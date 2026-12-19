#include "nolimits/commands/delete_beam_command.hpp"

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/log_function.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/add_beam_node_command.hpp"
#include "nolimits/commands/add_footer_node_command.hpp"
#include "nolimits/commands/add_free_node_command.hpp"
#include "nolimits/commands/change_beam_start_or_end_node_command.hpp"
#include "nolimits/commands/modify_beam_node_rel_pos_command.hpp"
#include "nolimits/commands/move_support_beam_node_between_beams_command.hpp"
#include "nolimits/park.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/support_flags.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace nolimits {
DeleteBeamCommand::DeleteBeamCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_beam_index)
    : ParkCommand(owner), coaster_index(new_coaster_index), beam_index(new_beam_index) {
    set_name("Delete Beam");
}

DeleteBeamCommand::~DeleteBeamCommand() = default;

void DeleteBeamCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    std::string error;
    auto const flags = support_flags_from_properties(1);
    auto const inserted = supports->insert_beam(true, beam_index, &start_handle, &end_handle, false, BeamType::none, &flags, 0.0f, 0.0f, 0.0f, ~std::uint32_t{0}, &error);
    if (!inserted) {
        engine::log_error("Error while inserting beam: %s\n", error.c_str());
    }
    ASSERT(inserted);
    supports->beams_pick_object->restore_pick_memento(memento.get());
    coaster->add_supports_changes();
}
}
