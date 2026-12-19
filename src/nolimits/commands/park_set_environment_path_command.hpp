#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"

namespace nolimits {
struct ParkSetEnvironmentPathCommand : ParkCommand {
    static engine::IntrusivePointer<NLCommand> create(Park* park, engine::FilePath const& path);

    using ParkCommand::ParkCommand;
    engine::FilePath previous_environment_path;
    engine::FilePath environment_path;

    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
