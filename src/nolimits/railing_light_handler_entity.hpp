#pragma once

#include "engine/entity.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/matrix.hpp"
#include "engine/tick_entity_data.hpp"
#include "engine/vector.hpp"
#include "nolimits/final_render_coaster_internal_entity.hpp"
#include "nolimits/track.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {

struct CoasterIntern;
struct SceneObjectInstance;

enum class RailingLightState {
    off,
    on,
    unknown,
};

struct RailingLightHandlerEntity : FinalRenderCoasterInternalEntity {
    RailingLightHandlerEntity(CoasterIntern* intern, engine::JobState* job, SceneObjectInstance* scene_instance, Track const* source_track,
                                engine::Matrix4x3rm<float> const* frame, engine::Vector3<float> const* source_offset, bool is_flipped);
    ~RailingLightHandlerEntity() override;
    void play_begin() override;
    void tick(engine::TickEntityData const* data) override;
    void play_end() override;

    engine::IntrusivePointer<SceneObjectInstance> instance;
    Track track;
    engine::Vector3<float> offset;
    engine::Matrix4x3rm<float> local_transform;
    engine::Matrix4x3rm<float> track_transform;
    std::int32_t light_on_element = 0;
    std::int32_t light_off_element = 0;
    RailingLightState light_state{};
    bool flipped = false;
    bool refresh_pending = false;

    void update(engine::JobState* job, bool lights_on);
    void apply_light_state(engine::JobState* job, bool lights_on) const;
};

}
