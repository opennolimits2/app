#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/path_data.hpp"

#include <cstdint>

namespace nolimits {
struct Park;
struct PathTextureSelection;

struct ChangePathCommand : ParkCommand {
    PathData old_data;
    PathData new_data;
    std::int32_t path_index = 0;

    ChangePathCommand(Park* owner, PathData const& previous_data, PathData const& changed_data, std::int32_t changed_path_index);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;

    static engine::IntrusivePointer<NLCommand> create(Park* owner, PathTextureSelection const* selection, std::int32_t path_index);

private:
    void replace_path(engine::JobState* job_state, PathData const* data);
};

}
