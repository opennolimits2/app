#pragma once

#include "nolimits/final_render_coaster_internal_entity.hpp"
#include "nolimits/railing_light_handler_entity.hpp"

namespace nolimits {
struct StationAmbienceSoundsHandlerEntity : FinalRenderCoasterInternalEntity {
    StationAmbienceSoundsHandlerEntity(CoasterIntern* owner, void* unused_argument, SceneObjectInstance* scene_instance);
    ~StationAmbienceSoundsHandlerEntity() override;
    void play_end() override;

    engine::IntrusivePointer<SceneObjectInstance> instance;
};
}
