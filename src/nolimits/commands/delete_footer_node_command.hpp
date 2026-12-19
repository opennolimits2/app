#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/support_handle.hpp"

#include <cstdint>

namespace nolimits {
struct DeleteFooterNodeCommand : ParkCommand {
    std::int32_t coaster_index = 0;
    std::int32_t node_index = 0;
    engine::IntrusivePointer<engine::RefObject> memento;

    DeleteFooterNodeCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_node_index);
    ~DeleteFooterNodeCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
