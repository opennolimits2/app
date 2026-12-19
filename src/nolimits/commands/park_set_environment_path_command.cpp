#include "nolimits/commands/park_set_environment_path_command.hpp"

#include "nolimits/command_creation.hpp"
#include "nolimits/park.hpp"

namespace nolimits {
engine::IntrusivePointer<NLCommand> ParkSetEnvironmentPathCommand::create(Park* park, engine::FilePath const& path) {
    auto* created = new ParkSetEnvironmentPathCommand(park);
    created->previous_environment_path.assign(park->environment_path());
    created->environment_path.assign(path);
    return named_command(created, "Set Environment");
}

bool ParkSetEnvironmentPathCommand::execute(engine::JobState*) {
    park->set_environment_path(environment_path);
    park->changes |= ParkChange::environment;
    return true;
}

void ParkSetEnvironmentPathCommand::undo(engine::JobState*) {
    park->set_environment_path(previous_environment_path);
    park->changes |= ParkChange::environment;
}
}
