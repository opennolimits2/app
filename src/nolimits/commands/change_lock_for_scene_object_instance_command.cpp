#include "nolimits/commands/change_lock_for_scene_object_instance_command.hpp"

#include "nolimits/park.hpp"
#include "nolimits/scene_object_instance.hpp"

namespace nolimits {
bool ChangeLockForSceneObjectInstanceCommand::execute(engine::JobState*) {
    auto* const instance = park->valid_scene_object_instance(instance_index);
    if (instance == nullptr) {
        return false;
    }
    auto const currently_locked = has_flag(instance->flags, SceneObjectInstanceFlag::locked);
    if (locked == currently_locked) {
        return false;
    }
    instance->set_locked(locked);
    park->mark_scene_object_instance_changed(instance);
    return true;
}

void ChangeLockForSceneObjectInstanceCommand::undo(engine::JobState*) {
    auto* const instance = park->valid_scene_object_instance(instance_index);
    if (instance == nullptr) {
        return;
    }
    instance->set_locked(!locked);
    park->mark_scene_object_instance_changed(instance);
}
}
