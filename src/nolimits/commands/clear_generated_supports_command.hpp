#pragma once

#include "nolimits/commands/park_command.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
struct Park;
struct Support;

struct ClearGeneratedSupportsCommand : ParkCommand {
    std::int32_t coaster_index = 0;

    ClearGeneratedSupportsCommand(Park* owner, std::int32_t index);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;

private:
    template <typename Node>
    static void collect_generated(std::vector<std::unique_ptr<Node>> const& nodes, std::vector<Support*>& collected);
};
}
