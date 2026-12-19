#pragma once

#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct Park;

struct DeselectVertexCommand : ParkCommand {
    using ParkCommand::ParkCommand;
    std::int32_t coaster_index = 0;
    std::int32_t custom_track_index = 0;
    std::int32_t vertex_index = 0;

    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};

}
