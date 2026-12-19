#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/path_data.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct Park;

struct DeletePathCommand : ParkCommand {
    PathData data;
    std::int32_t path_index = 0;

    DeletePathCommand(Park* owner, PathData const* new_data, std::int32_t new_path_index);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};

}
