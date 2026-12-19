#include "engine/get_affected_by_shadow_lights_objects_iterator.hpp"

#include "engine/game_object.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/view_state.hpp"

#include <algorithm>

namespace engine {
GetAffectedByShadowLightsObjectsIterator::GetAffectedByShadowLightsObjectsIterator(VisibleObjectList* receivers, ViewState const* view)
    : receivers(receivers), view(view) {}

bool GetAffectedByShadowLightsObjectsIterator::accepts(GameObject* object) {
    if (has_flag(object->flags, GameObjectFlag::unaffected_by_lights)) {
        return false;
    }
    auto const selected = object->select_level_of_detail(*view);
    if (selected == -1) {
        return false;
    }
    level_of_detail = selected;
    return true;
}

void GetAffectedByShadowLightsObjectsIterator::apply(GameObject* object) {
    receivers->push_back({.object = object, .level_of_detail = level_of_detail});
}
}
