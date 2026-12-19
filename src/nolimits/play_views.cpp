#include "nolimits/play_views.hpp"

#include "engine/angle.hpp"
#include "engine/job_state.hpp"
#include "engine/scalar_math.hpp"
#include "engine/sound_layer_impl.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/stereo_view_setup.hpp"
#include "nolimits/external_ride_camera.hpp"
#include "nolimits/external_ride_view.hpp"
#include "nolimits/fly_by_view.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_lifecycle.hpp"
#include "nolimits/play_perspective_common_view.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/play_view_controller.hpp"
#include "nolimits/player_walk_view.hpp"
#include "nolimits/pursuit_view.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/ride_view.hpp"
#include "nolimits/target_view.hpp"
#include "nolimits/user_interface.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace nolimits {

PlayViews::PlayViews()
    : own_view_controller(),
      perspective_view(),
      walk_view(),
      ride_view(),
      fly_by_view(),
      pursuit_view(),
      target_view(),
      external_ride_view() {
    camera_setup.initialize_play_camera();
    walk_view.velocity = {};
    perspective_view.controller = &own_view_controller;
    auto const type = walk_view.mode == PlayerWalkMode::flying ? PlayViewType::fly : PlayViewType::walk;
    own_view_controller.set_view(&walk_view, type, 3, nullptr);
}

namespace {
bool is_walk_or_fly(PlayViewType type) {
    return type == PlayViewType::fly || type == PlayViewType::walk;
}
}

bool PlayViews::is_walk_view() const {
    return perspective_view.controller->current_type == PlayViewType::walk;
}

bool PlayViews::is_fly_view() const {
    return perspective_view.controller->current_type == PlayViewType::fly;
}

bool PlayViews::is_ride_view() const {
    return perspective_view.controller->current_type == PlayViewType::ride;
}

bool PlayViews::is_fly_by_view() const {
    return perspective_view.controller->current_type == PlayViewType::fly_by;
}

bool PlayViews::is_pursuit_view() const {
    return perspective_view.controller->current_type == PlayViewType::pursuit;
}

bool PlayViews::is_target_view() const {
    return perspective_view.controller->current_type == PlayViewType::target;
}

bool PlayViews::is_external_ride_view() const {
    return perspective_view.controller->current_type == PlayViewType::external_ride;
}

float PlayViews::walk_view_yaw() const {
    return walk_view.yaw;
}

void PlayViews::set_walk_view_yaw(float yaw) {
    walk_view.yaw = static_cast<float>(engine::wrap_radians(static_cast<double>(yaw), true));
}

void PlayViews::on_view_type_changed(PlayViewType previous_type, PlayViewType new_type) {
    camera_tracked = false;
    camera_velocity = {};
    previous_camera_position = {};
    if (is_walk_or_fly(previous_type) && is_walk_or_fly(new_type)) {
        return;
    }
    walk_view.velocity = {};
}

void PlayViews::reset_view_pitches() {
    fly_by_view.pitch = 0;
    walk_view.pitch = 0;
    ride_view.reset_pitch();
    pursuit_view.pitch = 0;
    external_ride_view.reset_pitch();
}

void PlayViews::place_camera(engine::Vector3<float> const* position, engine::Vector3<float> const* direction, engine::Vector3<float> const* up) {
    perspective_view.place_camera(position, direction, up);
}

void PlayViews::rotate(float yaw_delta, float pitch_delta) {
    if (yaw_delta == 0 && pitch_delta == 0) {
        return;
    }
    perspective_view.rotate(yaw_delta, pitch_delta);
}

namespace {
constexpr std::int32_t START_VIEW_TRANSITION_REQUEST = 3;

float limited_start_pitch(float pitch) {
    auto const clamped = pitch > -engine::radians(63.0f) ? std::fmin(pitch, engine::radians(63.0f)) : -engine::radians(63.0f);
    return !head_mounted_mode() ? clamped : 0.0f;
}

void start_flying(PlayViews* views, ViewOrigin const* origin) {
    auto& walk = views->walk_view;
    walk.mode = PlayerWalkMode::flying;
    walk.state = walk.state & ~WalkState::platform_attached;
    views->perspective_view.controller->set_view(&walk, PlayViewType::fly, 0, origin);
}
}

void PlayViews::start_walking(ViewOrigin const* origin) {
    auto& walk = walk_view;
    walk.mode = PlayerWalkMode::walking;
    walk.pitch = limited_start_pitch(walk.pitch);
    walk.state = walk.state | WalkState::probing_ground;
    perspective_view.controller->set_view(&walk, PlayViewType::walk, 0, origin);
}

bool PlayViews::can_enter_ride_view() {
    auto* const play = Play::instance();
    if (play == nullptr) {
        return false;
    }
    auto* const ride = play->current_ride();
    if (ride == nullptr) {
        return false;
    }
    return ride->ensure_selection();
}

void PlayViews::start_free_view(PlayViewType type, ViewOrigin const* origin) {
    if (type == PlayViewType::fly || type == PlayViewType::walk) {
        return;
    }
    auto const walking = walk_view.mode == PlayerWalkMode::walking;
    if (!perspective_view.controller->can_switch_to(PlayViewType::none)) {
        return;
    }
    if (walking) {
        start_walking(origin);
        return;
    }
    start_flying(this, origin);
}

void PlayViews::switch_to_ride_attached_view(PlayView* view, PlayViewType type, std::int32_t transition_request) {
    auto* const play = Play::instance();
    if (play == nullptr) {
        return;
    }
    auto* const ride = play->current_ride();
    if (ride == nullptr || !ride->ensure_selection()) {
        return;
    }
    auto* const controller = perspective_view.controller;
    if (controller->current_type == type || !controller->can_switch_to(static_cast<PlayViewType>(transition_request))) {
        return;
    }
    controller->set_view(view, type, transition_request, nullptr);
}

void PlayViews::switch_to_walk_view(void const* origin, std::int32_t transition_request) {
    if (perspective_view.controller->current_type == PlayViewType::walk) {
        return;
    }
    if (!perspective_view.controller->can_switch_to(static_cast<PlayViewType>(transition_request))) {
        return;
    }
    walk_view.mode = PlayerWalkMode::walking;
    walk_view.pitch = limited_start_pitch(walk_view.pitch);
    walk_view.state = walk_view.state | WalkState::probing_ground;
    perspective_view.controller->set_view(&walk_view, PlayViewType::walk, transition_request, static_cast<ViewOrigin const*>(origin));
}

void PlayViews::switch_to_ride_view(std::int32_t transition_request) {
    switch_to_ride_attached_view(&ride_view,PlayViewType::ride, transition_request);
}

void PlayViews::switch_to_free_view(void const* origin, std::int32_t transition_request) {
    auto* const controller = perspective_view.controller;
    auto const type = controller->current_type;
    if (type == PlayViewType::fly || type == PlayViewType::walk) {
        return;
    }
    auto const walking = walk_view.mode == PlayerWalkMode::walking;
    if (!controller->can_switch_to(static_cast<PlayViewType>(transition_request))) {
        return;
    }
    if (!walking) {
        walk_view.mode = PlayerWalkMode::flying;
        walk_view.state = walk_view.state & ~WalkState::platform_attached;
        controller->set_view(&walk_view, PlayViewType::fly, transition_request, static_cast<ViewOrigin const*>(origin));
        return;
    }
    walk_view.mode = PlayerWalkMode::walking;
    walk_view.pitch = limited_start_pitch(walk_view.pitch);
    walk_view.state = walk_view.state | WalkState::probing_ground;
    controller->set_view(&walk_view, PlayViewType::walk, transition_request, static_cast<ViewOrigin const*>(origin));
}

void PlayViews::switch_to_external_camera(ExternalRideCamera* camera, std::int32_t transition_request) {
    if (camera == nullptr) {
        return;
    }
    auto const request = !camera->morphing_enabled ? transition_request : 2;
    if (!perspective_view.controller->can_switch_to(static_cast<PlayViewType>(request))) {
        return;
    }
    walk_view.state = walk_view.state & ~WalkState::platform_attached;
    if (camera->ride_attached) {
        Play::instance()->select_ride(camera->ride_index, camera->train_index, camera->car_index, camera->seat_index);
        auto* const play = Play::instance();
        if (play == nullptr) {
            return;
        }
        auto* const ride = play->current_ride();
        if (ride == nullptr || !ride->ensure_selection()) {
            return;
        }
        auto* const controller = perspective_view.controller;
        if (controller->current_type == PlayViewType::ride || !controller->can_switch_to(static_cast<PlayViewType>(request))) {
            return;
        }
        controller->set_view(&ride_view,PlayViewType::ride, request, nullptr);
        return;
    }
    auto* const controller = perspective_view.controller;
    if (controller->current_type == PlayViewType::external_ride) {
        return;
    }
    external_ride_view.set_camera(camera);
    controller->set_view(&external_ride_view,PlayViewType::external_ride, request, nullptr);
}

void PlayViews::switch_to_fly_by_view(std::int32_t transition_request) {
    switch_to_ride_attached_view(&fly_by_view,PlayViewType::fly_by, transition_request);
}

void PlayViews::switch_to_pursuit_view(std::int32_t transition_request) {
    switch_to_ride_attached_view(&pursuit_view,PlayViewType::pursuit, transition_request);
}

void PlayViews::switch_to_target_view(std::int32_t transition_request) {
    if (perspective_view.controller->current_type == PlayViewType::target) {
        return;
    }
    if (!perspective_view.controller->can_switch_to(static_cast<PlayViewType>(transition_request))) {
        return;
    }
    target_view.eye = {.x = walk_view.position.x, .y = walk_view.eye_height + walk_view.position.y, .z = walk_view.position.z};
    target_view.update_matrix();
    perspective_view.controller->set_view(&target_view,PlayViewType::target, 0, nullptr);
}

void PlayViews::set_target_view_automatic_zoom(bool enabled) {
    target_view.has_zoom = enabled;
    MainCommandQueue::instance()->post_message_format("Automatic Zoom %s", enabled ? "On" : "Off");
}

void PlayViews::switch_to_fly_view(void const* origin, std::int32_t transition_request) {
    if (perspective_view.controller->current_type == PlayViewType::fly) {
        return;
    }
    if (!perspective_view.controller->can_switch_to(static_cast<PlayViewType>(transition_request))) {
        return;
    }
    walk_view.mode = PlayerWalkMode::flying;
    walk_view.state = walk_view.state & ~WalkState::platform_attached;
    perspective_view.controller->set_view(&walk_view, PlayViewType::fly, transition_request, static_cast<ViewOrigin const*>(origin));
}

void PlayViews::apply_start_view_mode(bool tight_ground_margin) {
    auto* const controller = perspective_view.controller;
    auto const type = controller->current_type;
    auto& walk = walk_view;
    if (type != PlayViewType::walk && type != PlayViewType::fly) {
        if (!tight_ground_margin) {
            walk.mode = PlayerWalkMode::flying;
            walk.state = walk.state & ~WalkState::platform_attached;
            return;
        }
        walk.mode = PlayerWalkMode::walking;
        walk.pitch = limited_start_pitch(walk.pitch);
        walk.state = walk.state | WalkState::probing_ground;
        return;
    }
    if (!tight_ground_margin) {
        if (type == PlayViewType::fly || !controller->can_switch_to(static_cast<PlayViewType>(START_VIEW_TRANSITION_REQUEST))) {
            return;
        }
        walk.mode = PlayerWalkMode::flying;
        walk.state = walk.state & ~WalkState::platform_attached;
        perspective_view.controller->set_view(&walk, PlayViewType::fly, START_VIEW_TRANSITION_REQUEST, nullptr);
        return;
    }
    if (type == PlayViewType::walk || !controller->can_switch_to(static_cast<PlayViewType>(START_VIEW_TRANSITION_REQUEST))) {
        return;
    }
    walk.mode = PlayerWalkMode::walking;
    walk.pitch = limited_start_pitch(walk.pitch);
    walk.state = walk.state | WalkState::probing_ground;
    perspective_view.controller->set_view(&walk, PlayViewType::walk, START_VIEW_TRANSITION_REQUEST, nullptr);
}

ViewCycleState PlayViews::cycle_state(PlayViewType* kind, PlayViewCycleSlot* index) const {
    if (is_walk_view()) {
        *kind = PlayViewType::walk;
        return ViewCycleState::free_view;
    }
    if (is_fly_view()) {
        *kind = PlayViewType::fly;
        return ViewCycleState::free_view;
    }
    if (is_target_view()) {
        *index = target_view.has_zoom ? PlayViewCycleSlot::target_automatic_zoom : PlayViewCycleSlot::target_manual_zoom;
        return ViewCycleState::cycling;
    }
    if (is_fly_by_view()) {
        *index = PlayViewCycleSlot::fly_by;
        return ViewCycleState::cycling;
    }
    if (is_pursuit_view()) {
        *index = PlayViewCycleSlot::pursuit;
        return ViewCycleState::cycling;
    }
    if (is_ride_view()) {
        *index = PlayViewCycleSlot::ride;
        return ViewCycleState::cycling;
    }
    return is_external_ride_view() ? ViewCycleState::external_ride : ViewCycleState::free_view;
}

bool PlayViews::has_view_transition_pending() const {
    if (perspective_view.controller->current_type != PlayViewType::external_ride) {
        return false;
    }
    return external_ride_view.has_pending_view_transition();
}

void PlayViews::apply_view_transition() {
    auto const type = perspective_view.controller->current_type;
    PlayView* source = nullptr;
    if (type == PlayViewType::external_ride) {
        source = &external_ride_view;
    } else if (type == PlayViewType::ride) {
        source = &ride_view;
    } else {
        return;
    }
    ViewOrigin origin{};
    origin.direction = {.x = 0, .y = 0, .z = -1};
    origin.up = {.x = 0, .y = 1, .z = 0};
    origin.tight_ground_margin = false;
    origin.loose_ground_margin = true;
    origin.blend_transition = true;
    ViewExitPlacement placement;
    placement.position = origin.position;
    placement.forward = origin.direction;
    placement.up = origin.up;
    placement.position_valid = origin.tight_ground_margin;
    placement.orientation_valid = origin.loose_ground_margin;
    placement.harness_open = origin.blend_transition;
    auto const placed = source->exit_placement(&placement);
    origin.position = placement.position;
    origin.direction = placement.forward;
    origin.up = placement.up;
    origin.tight_ground_margin = placement.position_valid;
    origin.loose_ground_margin = placement.orientation_valid;
    origin.blend_transition = placement.harness_open;
    if (!placed) {
        start_free_view(perspective_view.controller->current_type, nullptr);
        return;
    }
    if (!origin.tight_ground_margin) {
        start_free_view(perspective_view.controller->current_type, &origin);
        return;
    }
    if (perspective_view.controller->current_type == PlayViewType::walk) {
        return;
    }
    if (!perspective_view.controller->can_switch_to(PlayViewType::none)) {
        return;
    }
    start_walking(&origin);
}

void PlayViews::update_step(std::int32_t index, std::int32_t count, bool, float real_step_duration, float) {
    perspective_view.controller->update(real_step_duration, index, count, ignore_input);
    auto* const controller = perspective_view.controller;
    controller->compute_camera();
    auto const position = controller->camera_position;
    if (!camera_tracked) {
        previous_camera_position = position;
        camera_tracked = true;
        return;
    }
    if (real_step_duration >= 0x1p-22f) {
        camera_velocity.z = (position.z - previous_camera_position.z) / real_step_duration;
        camera_velocity.x = (position.x - previous_camera_position.x) / real_step_duration;
        camera_velocity.y = (position.y - previous_camera_position.y) / real_step_duration;
    }
    previous_camera_position = position;
}

PlayViews::~PlayViews() {
    perspective_view.controller->set_view(nullptr, PlayViewType::none, 3, nullptr);
    perspective_view.controller = nullptr;
}

void PlayViews::reset() {
    engine::JobState job;
    walk_view.load_foot_step_sounds(job);
    ignore_input = false;
    auto& walk = walk_view;
    if (walk.mode == PlayerWalkMode::restricted || walk.mode == PlayerWalkMode::locked) {
        walk.mode = PlayerWalkMode::flying;
    }
    walk.forward = {};
    walk.right = {};
    walk.matrix = engine::Matrix4x3rm<float>::identity();
    walk.platform_surface = WalkSurface{};
    walk.platform_entity = 0;
    walk.state = {};
    walk.pitch = 0;
    walk.yaw = 0;
    walk.roll = 0;
    walk.position = {};
    walk.velocity = {};
    walk.eye_height = 0;
    walk.move_speed = 0;
    walk.landing_recovery_time = 0;
    walk.platform_local_position = {};
    walk.platform_previous_position = {};
    walk.platform_direction = {};
    walk.platform_yaw = 0;
    walk.step_distance = 0;
    walk.step_phase = 0;
    walk.input_vertical = 0;
    walk.input_forward = 0;
    walk.input_right = 0;
    walk.bounce_height = 0;
    walk.collision_minimum_offset = {};
    walk.collision_maximum_offset = {};
    walk.step_speed = 0;
    walk.elapsed_time = 0;
    walk.impact_start_time = 0;
    walk.bounce_start_time = 0;
    walk.move_speed_class = MoveSpeedClass::slow;
    walk.smoothed_eye_height = 0;
    walk.impact_depth = 0;
    ride_view.reset();
    camera_tracked = false;
    camera_velocity = {};
    previous_camera_position = {};
}

void PlayViews::release() {
    auto& walk = walk_view;
    external_ride_view.release_camera();
    walk.ground_step_sounds.reset();
    walk.step_sounds.reset();
    walk.bounce_sound.reset();
    auto const type = walk.mode == PlayerWalkMode::flying ? PlayViewType::fly : PlayViewType::walk;
    perspective_view.controller->set_view(&walk,type, 6, nullptr);
    ignore_input = false;
}
}
