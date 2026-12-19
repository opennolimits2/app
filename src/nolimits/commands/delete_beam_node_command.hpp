#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/support_handle.hpp"

#include <cstdint>

namespace nolimits {
struct DeleteBeamNodeCommand : ParkCommand {
    std::int32_t coaster_index = 0;
    std::int32_t beam_index = 0;
    std::int32_t node_index = 0;
    engine::IntrusivePointer<engine::RefObject> memento;

    DeleteBeamNodeCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_beam_index, std::int32_t new_node_index);
    ~DeleteBeamNodeCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
