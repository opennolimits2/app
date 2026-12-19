#pragma once

#include "nolimits/commands/park_command.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
struct Park;

struct FixTrainsStartBlockNameCommand : ParkCommand {
    std::vector<std::int32_t> block_indices;
    std::string previous_name;
    std::string name;
    std::int32_t coaster_index = 0;
    bool first_execution = true;

    FixTrainsStartBlockNameCommand(Park* owner, std::int32_t new_coaster_index, char const* new_previous_name, char const* new_name);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
