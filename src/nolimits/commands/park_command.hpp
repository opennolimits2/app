#pragma once

#include "nolimits/command.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
struct Park;
struct Support;
struct Supports;

struct ParkCommand : NLCommand {
    explicit ParkCommand(Park* owner) : park(owner) {
    }

    Park* park;

    template <typename Command, typename... Arguments>
    bool run_delete_command(engine::JobState* job_state, Arguments... arguments);
    bool delete_supports(engine::JobState* job_state, std::int32_t coaster_index, Supports* supports, std::vector<Support*>& deleted_supports);
};
}
