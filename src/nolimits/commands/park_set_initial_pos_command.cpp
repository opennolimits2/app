#include "nolimits/commands/park_set_initial_pos_command.hpp"

#include "nolimits/park.hpp"
#include "nolimits/scene_object_instance.hpp"

namespace nolimits {
bool ParkSetInitialPosCommand::execute(engine::JobState*) {
    previous_enabled = park->initial_position_enabled;
    previous_position = park->initial_position;
    previous_yaw = park->initial_yaw;
    previous_pitch = park->initial_pitch;
    park->set_initial_position(enabled, position, yaw, pitch);
    park->changes |= ParkChange::park_settings;
    return true;
}

void ParkSetInitialPosCommand::undo(engine::JobState*) {
    park->set_initial_position(previous_enabled, previous_position, previous_yaw, previous_pitch);
    park->changes |= ParkChange::park_settings;
}

engine::IntrusivePointer<NLCommand> ParkSetInitialPosCommand::create(Park* park, bool enabled, engine::Vector3<float> const& position, float yaw,
                                                                     float pitch) {
    auto* created = new ParkSetInitialPosCommand(park);
    created->enabled = enabled;
    created->position = position;
    created->yaw = yaw;
    created->pitch = pitch;
    created->set_name(enabled ? "Set Initial Position" : "Reset Initial Position");
    return engine::IntrusivePointer<NLCommand>{created};
}
}
