#include "nolimits/auto_remove_temp_trigger.hpp"

#include "nolimits/branch_track.hpp"
#include "nolimits/track_trigger.hpp"

namespace nolimits {

AutoRemoveTempTrigger::AutoRemoveTempTrigger() : engine::GameObject(engine::GameObjectFlag::excluded_from_octree) {}

AutoRemoveTempTrigger::~AutoRemoveTempTrigger() {
    if (branch_track != nullptr) {
        branch_track->remove_temporary_trigger(trigger.get());
    }
}
}
