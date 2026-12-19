#include "nolimits/station_ambience_sounds_handler_entity.hpp"

#include "nolimits/coaster_intern.hpp"
#include "nolimits/scene_object_instance.hpp"

namespace nolimits {
StationAmbienceSoundsHandlerEntity::StationAmbienceSoundsHandlerEntity(CoasterIntern* owner, void*, SceneObjectInstance* scene_instance) {
    owner_intern = owner;
    instance = engine::IntrusivePointer<SceneObjectInstance>::retained(scene_instance);
    scene_instance->set_elements_visible(false);
}

StationAmbienceSoundsHandlerEntity::~StationAmbienceSoundsHandlerEntity() = default;

void StationAmbienceSoundsHandlerEntity::play_end() {
    instance->set_elements_visible(false);
}
}
