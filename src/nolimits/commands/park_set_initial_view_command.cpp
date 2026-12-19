#include "nolimits/commands/park_set_initial_view_command.hpp"

#include "nolimits/park.hpp"
#include "nolimits/scene_object_instance.hpp"

namespace nolimits {
bool ParkSetInitialViewCommand::execute(engine::JobState*) {
    previous_view = park->initial_view;
    park->set_initial_view(view);
    park->changes |= ParkChange::park_settings;
    return true;
}

void ParkSetInitialViewCommand::undo(engine::JobState*) {
    park->set_initial_view(previous_view);
    park->changes |= ParkChange::park_settings;
}
}
