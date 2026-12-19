#include "nolimits/railing_light_handler_entity.hpp"

#include "engine/engine.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/final_render_coaster_internal_entity.hpp"
#include "nolimits/park.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_instance_control.hpp"

#include <cmath>
#include <cstdint>

namespace nolimits {
namespace {

float placement_angle(bool flipped) {
    return !flipped ? -engine::radians(90.0f) : engine::radians(90.0f);
}

}

void RailingLightHandlerEntity::apply_light_state(engine::JobState* job, bool lights_on) const {
    auto* const scene_instance = instance.get();
    set_scene_object_element_visible(scene_instance, light_on_element, lights_on);
    set_scene_object_element_visible(scene_instance, light_off_element, !lights_on);
    scene_instance->set_all_lights_enabled(lights_on);
    scene_instance->update_transform(job);
}

RailingLightHandlerEntity::RailingLightHandlerEntity(CoasterIntern* intern, engine::JobState* job, SceneObjectInstance* scene_instance,
                                                         Track const* source_track, engine::Matrix4x3rm<float> const* frame,
                                                         engine::Vector3<float> const* source_offset, bool is_flipped) {
    owner_intern = intern;
    instance = engine::IntrusivePointer<SceneObjectInstance>::retained(scene_instance);
    track = *source_track;
    offset = *source_offset;
    local_transform = *frame;
    flipped = is_flipped;
    light_state = RailingLightState::unknown;
    refresh_pending = true;
    light_on_element = scene_instance->element_index("lighton");
    light_off_element = scene_instance->element_index("lightoff");
    update(job, false);
    engine::register_tick_entity(this, false);
}

RailingLightHandlerEntity::~RailingLightHandlerEntity() {
    engine::unregister_tick_entity(this);
}

void RailingLightHandlerEntity::update(engine::JobState* job, bool lights_on) {
    auto const previous_state = light_state;
    auto const requested_state = lights_on ? RailingLightState::on : RailingLightState::off;
    if (previous_state != requested_state) {
        light_state = requested_state;
    }
    auto* const scene_instance = instance.get();
    if (track.is_movable_branch()) {
        engine::Matrix4x3rm<float> current_transform;
        track.base_track->placed_frame(current_transform);
        if (!(current_transform != track_transform) && !refresh_pending) {
            if (previous_state != requested_state) {
                apply_light_state(job, lights_on);
            }
            return;
        }
        track_transform = current_transform;
        refresh_pending = false;
        auto composed = current_transform * local_transform;
        composed.rotate_locally_around_y(placement_angle(flipped));
        engine::Vector3<float> rotation;
        engine::Vector3<float> translation;
        engine::Vector3<float> scales;
        decompose_scene_object_matrix(composed, rotation, translation, scales);
        engine::transform_point_matrix4x3rm_dispatched(current_transform, offset, translation);
        scene_instance->set_translation(translation);
        scene_instance->set_rotation(rotation);
        apply_light_state(job, lights_on);
        return;
    }
    if (!refresh_pending) {
        if (previous_state != requested_state) {
            apply_light_state(job, lights_on);
        }
        return;
    }
    refresh_pending = false;
    engine::Vector3<float> rotation;
    rotation.y = std::atan2(local_transform.rows[0][2], local_transform.rows[2][2]) + placement_angle(flipped);
    scene_instance->set_translation(offset);
    scene_instance->set_rotation(rotation);
    apply_light_state(job, lights_on);
}

void RailingLightHandlerEntity::play_begin() {
    engine::JobState job;
    update(&job, false);
}

void RailingLightHandlerEntity::tick(engine::TickEntityData const* data) {
    if (data->paused || !data->first_step) {
        return;
    }
    auto* const park = owner_intern->owner_coaster->park;
    if (park == nullptr) {
        return;
    }
    engine::JobState job;
    update(&job, park->sun_elevation() < 0.4f);
}

void RailingLightHandlerEntity::play_end() {
    engine::JobState job;
    update(&job, false);
}
}
