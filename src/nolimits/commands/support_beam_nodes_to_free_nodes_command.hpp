#pragma once

#include "engine/job_state.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/support_handle.hpp"
#include "nolimits/supports.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct Park;

struct BeamNodeSplit {
    SupportHandle handle;
    SupportBeamNode* beam_node = nullptr;
    float position = 0;
};

struct SupportBeamNodesToFreeNodesCommand : ParkCommand {
    std::vector<SupportHandle> handles;
    std::int32_t coaster_index = 0;

    SupportBeamNodesToFreeNodesCommand(Park* owner, std::int32_t new_coaster_index);
    ~SupportBeamNodesToFreeNodesCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    void execute_batch(engine::JobState* job_state, std::int32_t beam_index, std::uint64_t first, std::uint64_t count);

private:
    template <typename Command, typename... Arguments>
    void add_following_command(engine::JobState* job_state, Arguments... arguments);
};
}
