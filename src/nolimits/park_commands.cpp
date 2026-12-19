#include "nolimits/commands/change_hide_for_scene_object_instance_command.hpp"

#include "nolimits/commands/change_lock_for_scene_object_instance_command.hpp"
#include "nolimits/park.hpp"
#include "nolimits/scene_object_instance.hpp"

#include <cstdint>

namespace nolimits {
engine::IntrusivePointer<NLCommand> create_change_lock_command(Park* park, std::int32_t instance_index, bool locked) {
    auto* created = new ChangeLockForSceneObjectInstanceCommand(park);
    created->instance_index = instance_index;
    created->locked = locked;
    created->set_name(locked ? "Lock Object" : "Unlock Object");
    return engine::IntrusivePointer<NLCommand>{created};
}

engine::IntrusivePointer<NLCommand> create_change_hide_command(Park* park, std::int32_t instance_index, bool hidden) {
    auto* created = new ChangeHideForSceneObjectInstanceCommand(park);
    created->instance_index = instance_index;
    created->hidden = hidden;
    created->set_name(hidden ? "Hide Object" : "Unhide Object");
    return engine::IntrusivePointer<NLCommand>{created};
}
}
