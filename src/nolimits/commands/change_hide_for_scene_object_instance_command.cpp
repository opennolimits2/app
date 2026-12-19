#include "nolimits/commands/change_hide_for_scene_object_instance_command.hpp"

#include "nolimits/park.hpp"
#include "nolimits/scene_object_instance.hpp"

namespace nolimits {
bool ChangeHideForSceneObjectInstanceCommand::execute(engine::JobState*) {
    auto* const instance = park->valid_scene_object_instance(instance_index);
    if (instance == nullptr) {
        return false;
    }
    auto const currently_hidden = has_flag(instance->flags, SceneObjectInstanceFlag::hidden);
    if (hidden == currently_hidden) {
        return false;
    }
    instance->set_hidden(hidden);
    park->mark_scene_object_instance_changed(instance);
    return true;
}

void ChangeHideForSceneObjectInstanceCommand::undo(engine::JobState*) {
    auto* const instance = park->valid_scene_object_instance(instance_index);
    if (instance == nullptr) {
        return;
    }
    instance->set_hidden(!hidden);
    park->mark_scene_object_instance_changed(instance);
}
}
