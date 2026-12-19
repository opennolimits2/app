#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/support_handle.hpp"

#include <cstdint>

namespace nolimits {
struct DeleteBeamCommand : ParkCommand {
    std::int32_t coaster_index = 0;
    std::int32_t beam_index = 0;
    engine::IntrusivePointer<engine::RefObject> memento;
    SupportHandle start_handle;
    SupportHandle end_handle;

    DeleteBeamCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_beam_index);
    ~DeleteBeamCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
