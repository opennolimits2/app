#pragma once

#include "engine/tick_entity_data.hpp"
#include "engine/vector.hpp"
#include "nolimits/final_render_coaster_internal_entity.hpp"
#include "nolimits/railing_light_handler_entity.hpp"

#include <cstdint>

namespace nolimits {
struct StationLightHandlerEntity : FinalRenderCoasterInternalEntity {
    StationLightHandlerEntity(CoasterIntern* owner, void* unused_argument, SceneObjectInstance* scene_instance, bool blinking);
    ~StationLightHandlerEntity() override;
    void play_begin() override;
    void tick(engine::TickEntityData const* data) override;
    void play_end() override;

    engine::IntrusivePointer<SceneObjectInstance> instance;
    float brightness = 0;
    float random_phase = 0;
    float blink_timer = 0;
    engine::Vector3<float> light_color;
    std::int32_t light_index = 0;
    std::int32_t on_element = 0;
    std::int32_t off_element = 0;
    bool blinks = false;
    bool reset_pending = false;

    void update(float elapsed, bool lights_on);
};
}
