#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/beam_node_type.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/support_handle.hpp"

#include <cstdint>

namespace nolimits {
struct AddBeamNodeCommand : ParkCommand {
    static engine::IntrusivePointer<NLCommand> create(Park* park, std::int32_t coaster_index, SupportHandle const* handle, float relative_position,
                                                    BeamNodeType node_type);

    std::int32_t coaster_index = 0;
    std::int32_t inserted_index = -1;
    SupportHandle handle;
    float relative_position = 0;
    BeamNodeType node_type = BeamNodeType::standard_node;

    AddBeamNodeCommand(Park* owner, std::int32_t new_coaster_index, SupportHandle const* new_handle, float new_relative_position,
                         BeamNodeType new_node_type);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
