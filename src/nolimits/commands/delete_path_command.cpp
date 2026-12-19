#include "nolimits/commands/delete_path_command.hpp"

#include "nolimits/park.hpp"
#include "nolimits/paths.hpp"

#include <cstdint>

namespace nolimits {
DeletePathCommand::DeletePathCommand(Park* owner, PathData const* new_data, std::int32_t new_path_index)
    : ParkCommand(owner), data(*new_data), path_index(new_path_index) {
    set_name("Delete Path");
}

bool DeletePathCommand::execute(engine::JobState*) {
    park->path_collection()->delete_path_entry(path_index);
    park->changes |= ParkChange::paths;
    return true;
}

void DeletePathCommand::undo(engine::JobState* job_state) {
    park->path_collection()->add_path_entry(job_state, path_index, &data);
    park->changes |= ParkChange::paths;
}
}
