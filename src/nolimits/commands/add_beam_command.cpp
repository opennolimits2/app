#include "nolimits/commands/add_beam_command.hpp"

#include "engine/allege.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/park.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
AddBeamCommand::AddBeamCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_inserted_index,
                                   SupportBeamParameters const* new_parameters, bool new_allow_parallel_beam, bool new_select)
    : ParkCommandWithIndex(owner),
      coaster_index(new_coaster_index),
      inserted_index(new_inserted_index),
      parameters(*new_parameters),
      allow_parallel_beam(new_allow_parallel_beam),
      select(new_select) {
    set_name("Add Beam");
}

bool AddBeamCommand::execute(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const supports = coaster_reference->supports.get();
    auto const beam_count = static_cast<std::int32_t>(supports->beams.size());
    if (inserted_index == -1) {
        inserted_index = beam_count;
    } else {
        ASSERT(inserted_index >= 0 && inserted_index <= beam_count);
    }
    if (!supports->validate_beam_nodes(allow_parallel_beam, parameters.start, parameters.end, false, nullptr, nullptr, nullptr)) {
        return false;
    }
    if (!supports->insert_beam(allow_parallel_beam, inserted_index, &parameters.start, &parameters.end, false, parameters.type, &parameters.flags,
                               parameters.size.x, parameters.size.y, parameters.rotation, static_cast<std::uint32_t>(parameters.color), nullptr)) {
        return false;
    }
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(inserted_index));
    ASSERT_VECTOR_INDEX(position, supports->beams.size());
    auto* const beam = supports->beams[position].get();
    if (select) {
        beam->selected = true;
        select = false;
    }
    beam->start_extension = parameters.start_extension;
    beam->end_extension = parameters.end_extension;
    beam->set_offsets(parameters.beam_offset, 0.0f, parameters.start_height_offset, parameters.end_height_offset);
    return true;
}

void AddBeamCommand::undo(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    coaster_reference->supports->delete_beam_at(inserted_index);
}

std::int32_t AddBeamCommand::inserted_element_index() const {
    return inserted_index;
}

engine::IntrusivePointer<NLCommand> AddBeamCommand::create(Park* park, std::int32_t coaster_index, SupportBeamParameters const* parameters,
                                                           bool allow_parallel_beam, bool select) {
    return engine::IntrusivePointer<NLCommand>{new AddBeamCommand(park, coaster_index, -1, parameters, allow_parallel_beam, select)};
}
}
