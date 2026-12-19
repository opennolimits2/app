#include "nolimits/player_walk_view.hpp"

#include "engine/angle.hpp"
#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/engine.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/entity.hpp"
#include "engine/file_path.hpp"
#include "engine/foot_step_sound_setup.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/material.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/renderer.hpp"
#include "engine/scalar_math.hpp"
#include "engine/scene_query.hpp"
#include "engine/sound_layer.hpp"
#include "engine/sound_layer_impl.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/time_service.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/nativemethods/native_methods.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_bounds.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/player_walk.hpp"
#include "nolimits/rc_foot_step_sound.hpp"
#include "nolimits/rc_sound.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/units.hpp"
#include "nolimits/user_interface.hpp"
#include "nolimits/view_origin.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <numbers>

namespace nolimits {
namespace {
constexpr auto WALK_EYE_HEIGHT = 0.71f;

constexpr auto BOUNCE_RISE_DURATION = 0.15f;

constexpr auto IMPACT_DURATION = 0.2f;
}

void PlayerWalkView::head_offset(engine::Vector3<float>& head, float& pitch_offset, float& roll_offset) const {
    head = position;
    if (mode != PlayerWalkMode::walking) {
        pitch_offset = 0;
        roll_offset = 0;
    } else {
        pitch_offset = dot(velocity, forward) * -0.001f;
        roll_offset = dot(velocity, right) * 0.0012f;
    }
    auto height = head.y;
    if (!head_mounted_mode()) {
        auto intensity = std::max(step_speed, 5.4f);
        auto bob = std::fabs(static_cast<float>(std::sin(static_cast<double>(step_phase) * std::numbers::pi)));
        auto amplified = has_flag(state, WalkState::crouching);
        auto vertical = intensity * (bob * 0.001f);
        if (amplified) {
            vertical = vertical * 3;
        }
        pitch_offset = pitch_offset - vertical;
        auto lateral = intensity * (bob * 0.0006f);
        if (amplified) {
            lateral = lateral * 3;
        }
        if (!has_flag(state, WalkState::mirrored_step)) {
            lateral = -lateral;
        }
        roll_offset = roll_offset + lateral;
        auto lift = bob * step_speed;
        lift = lift * 0.005f;
        height = head.y + std::min(lift, 0.16f);
    }
    height = smoothed_eye_height + height;
    head.y = height;
    auto since_bounce = static_cast<float>(elapsed_time - bounce_start_time);
    if (since_bounce < BOUNCE_RISE_DURATION) {
        head.y = bounce_height * (since_bounce / BOUNCE_RISE_DURATION) + height;
    } else if (since_bounce < 0.45000002f) {
        head.y = bounce_height * ((since_bounce + -BOUNCE_RISE_DURATION) / -0.3f + 1) + height;
    }
    auto since_impact = static_cast<float>(elapsed_time - impact_start_time);
    if (since_impact < IMPACT_DURATION) {
        head.y = head.y - impact_depth * ((IMPACT_DURATION - since_impact) / IMPACT_DURATION);
    }
}

void PlayerWalkView::apply_head_matrix() {
    engine::Vector3<float> head;
    auto pitch_offset = 0.0f;
    auto roll_offset = 0.0f;
    head_offset(head, pitch_offset, roll_offset);
    matrix = engine::Matrix4x3rm<float>::from_translation(head);
    matrix.rotate_locally_around_y(-yaw);
    matrix.rotate_locally_around_z(-roll_offset);
    matrix.rotate_locally_around_x(pitch + pitch_offset);
}

void PlayerWalkView::update_camera() {
    if (!follow_platform()) {
        return;
    }
    apply_head_matrix();
}

void PlayerWalkView::look(engine::Vector3<float> const& new_position, engine::Vector3<float> const& direction) {
    state = state ^ WalkState::crouching;
    eye_height = WALK_EYE_HEIGHT;
    smoothed_eye_height = WALK_EYE_HEIGHT;
    auto const ground = new_position;
    position = {.x = ground.x, .y = ground.y + -WALK_EYE_HEIGHT, .z = ground.z};
    velocity = {};
    auto heading = std::atan2(-direction.x, -direction.z);
    auto squared_x = direction.x * direction.x;
    auto squared_z = direction.z * direction.z;
    auto elevation = std::atan2(direction.y, std::sqrt(squared_x + squared_z));
    yaw = -heading;
    pitch = head_mounted_mode() && mode == PlayerWalkMode::walking ? 0.0f : walk_pitch_limited(mode, elevation);
    apply_head_matrix();
}

void PlayerWalkView::reset_pitch() {
    pitch = 0;
}

void PlayerWalkView::camera(engine::Matrix4x3rm<float>& camera_matrix, bool& valid, engine::Vector3<float>& camera_position) const {
    camera_matrix = matrix;
    valid = true;
    camera_position = position;
    camera_position.y = eye_height + camera_position.y;
}

PlayerWalkView::PlayerWalkView() {
    mode = PlayerWalkMode::flying;
    matrix = engine::Matrix4x3rm<float>::identity();
    state = {};
    pitch = 0;
    yaw = 0;
    roll = 0;
    position = {};
    velocity = {};
    eye_height = 0;
    move_speed = 0;
    landing_recovery_time = 0;
    platform_entity = 0;
    platform_surface = WalkSurface{};
    platform_local_position = {};
    platform_previous_position = {};
    platform_direction = {};
    platform_yaw = 0;
    step_distance = 0;
    step_phase = 0;
    input_vertical = 0;
    input_forward = 0;
    input_right = 0;
    step_sound_index = -1;
    collision_minimum_offset = {};
    collision_maximum_offset = {};
    step_speed = 0;
    elapsed_time = 0;
    impact_start_time = 0;
    bounce_start_time = 0;
    move_speed_class = MoveSpeedClass::slow;
    smoothed_eye_height = 0;
    impact_depth = 0;
    bounce_height = 0;
    forward = {};
    right = {};
}

PlayerWalkView::~PlayerWalkView() {
    ground_step_sounds.reset();
    step_sounds.reset();
}

namespace {
constexpr auto HALF_PI = std::numbers::pi_v<float> / 2;

constexpr auto MINIMUM_LENGTH = 0x1p-22f;

constexpr auto MINIMUM_HEADING_LENGTH = 0.1f;

constexpr auto MINIMUM_DRAG_SPEED = 0.025f;

constexpr auto INPUT_SCALE = 127.0f;

constexpr auto MAXIMUM_STEP_DURATION = 0.066;

constexpr auto EYE_TO_FOOT_OFFSET = 0.71f;

constexpr auto GROUND_PROBE_STEP = 0.1f;

constexpr auto GROUND_PROBE_LIFT = 0.01f;

constexpr auto FOOT_DEPTH = 0.88f;
}

std::int32_t PlayerWalkView::next_step_sound_index() {
    auto const fraction = static_cast<double>(step_random.next()) / static_cast<double>(engine::LinearCongruentialRandom::MAXIMUM);
    auto const candidate = std::clamp(engine::round_to_integer(fraction * 3.0), 0, 3);
    auto const successor = candidate + 1 == 4 ? 0 : candidate + 1;
    step_sound_index = candidate == step_sound_index ? successor : candidate;
    return step_sound_index;
}

std::int32_t PlayerWalkView::sound_environment_level() const {
    engine::Vector3<float> probe = {.x = position.x, .y = position.y + -FOOT_DEPTH, .z = position.z};
    probe.y = probe.y + 0.027f;
    if (!(probe.y < 0)) {
        return 0;
    }
    std::int32_t index;
    float strength;
    if (Park::instance() == nullptr) {
        return 0;
    }
    if (Park::instance()->find_sound_environment(0, probe, index, strength)) {
        return 0;
    }
    auto const probed_height = eye_height + FOOT_DEPTH;
    probe.y = (position.y + -FOOT_DEPTH) + probed_height * 0.5f;
    if (!(probe.y < 0)) {
        return 1;
    }
    if (Park::instance() == nullptr) {
        return 1;
    }
    if (Park::instance()->find_sound_environment(0, probe, index, strength)) {
        return 1;
    }
    probe.y = probed_height + (position.y + -FOOT_DEPTH);
    if (!(probe.y < 0)) {
        return 2;
    }
    if (Park::instance() == nullptr) {
        return 2;
    }
    return Park::instance()->find_sound_environment(0, probe, index, strength) ? 2 : 3;
}

engine::Vector3<float> PlayerWalkView::wish_displacement(float time_step, WalkStepContext const& context, bool include_vertical) const {
    auto const vertical = include_vertical ? input_vertical : 0.0f;
    auto const forward_input = input_forward;
    auto const right_input = input_right;
    if (context.head_mounted_display != nullptr && context.head_mounted_display_motion) {
        auto head = context.head_mounted_display->orientation();
        head.rows[0][3] = 0;
        head.rows[1][3] = 0;
        head.rows[2][3] = 0;
        head.transpose_rotation();
        engine::Matrix4x3rm<float> const frame = {.rows = {{{context.right.x, context.up.x, -context.forward.x, 0.0f},
                                                           {context.right.y, context.up.y, -context.forward.y, 0.0f},
                                                           {context.right.z, context.up.z, -context.forward.z, 0.0f}}}};
        auto const combined = frame * head;
        engine::Vector3<float> const wish = {.x = right_input * time_step, .y = vertical * time_step, .z = forward_input * -time_step};
        return combined.rotate_vector(wish);
    }
    auto const x = context.forward.x * forward_input + right_input * context.right.x;
    auto y = context.forward.y * forward_input + right_input * context.right.y;
    y = vertical + y;
    auto const z = context.forward.z * forward_input + right_input * context.right.z;
    return {.x = x * time_step, .y = y * time_step, .z = z * time_step};
}

void PlayerWalkView::accelerate_toward(float time_step, engine::Vector3<float> const& direction, float speed, bool head_mounted_display,
                                         float acceleration) {
    if (acceleration == 0) {
        velocity.z = direction.z * speed;
        velocity.x = direction.x * speed;
        velocity.y = direction.y * speed;
        return;
    }
    auto const current = velocity;
    if (speed == 0 && head_mounted_display) {
        auto const braking = time_step * acceleration;
        auto const length = std::sqrt(current.x * current.x + current.y * current.y + current.z * current.z);
        engine::Vector3<float> normal;
        if (!(length < MINIMUM_LENGTH)) {
            auto const inverse_length = 1.0f / length;
            normal = {.x = current.x * inverse_length, .y = current.y * inverse_length, .z = current.z * inverse_length};
        }
        if (braking >= length) {
            velocity = {};
            return;
        }
        auto const removed_x = normal.x * braking;
        auto const removed_y = normal.y * braking;
        auto const removed_z = braking * normal.z;
        velocity.x = current.x - removed_x;
        velocity.y = current.y - removed_y;
        velocity.z = current.z - removed_z;
        return;
    }
    auto const aligned = current.x * direction.x + current.y * direction.y + current.z * direction.z;
    auto const deficit = speed - aligned;
    if (deficit == 0) {
        return;
    }
    auto step = 0.0f;
    if (!(deficit < 0)) {
        step = time_step * acceleration * speed;
        if (step > deficit) {
            step = deficit;
        }
    } else {
        if (!head_mounted_display) {
            return;
        }
        step = -acceleration * time_step * speed;
        if (step < deficit) {
            step = deficit;
        }
    }
    auto const added_x = direction.x * step;
    auto const added_y = direction.y * step;
    auto const added_z = direction.z * step;
    velocity.x = current.x + added_x;
    velocity.y = current.y + added_y;
    velocity.z = current.z + added_z;
}

void PlayerWalkView::apply_friction(WalkStepContext const& context) {
    auto const vertical = !has_flag(state, WalkState::grounded) ? velocity.y : 0.0f;
    auto const speed = std::sqrt(velocity.x * velocity.x + vertical * vertical + velocity.z * velocity.z);
    auto const ground_state = context.ground_state;
    if (ground_state != 0 && speed < 0.8f) {
        velocity.x = 0;
        velocity.z = 0;
        return;
    }
    if (speed <= MINIMUM_LENGTH) {
        velocity = {};
        return;
    }
    auto drag = 0.0f;
    if (mode == PlayerWalkMode::flying) {
        drag = std::max(speed, MINIMUM_DRAG_SPEED) * 5.0f + 0.0f;
    } else if (ground_state > 1) {
        drag = speed * static_cast<float>(ground_state) + 0.0f;
    } else {
        if (has_flag(state, WalkState::grounded) && !has_flag(context.ground_hit.surface.flags, SurfaceFlag::slippery)) {
            drag = std::max(speed, MINIMUM_DRAG_SPEED) * 6.0f + 0.0f;
        }
        drag = speed * speed * 0.00333f + drag;
        if (ground_state != 0) {
            drag = speed * static_cast<float>(ground_state) + drag;
        }
    }
    auto const reduced = speed - drag * context.time_step;
    if (reduced <= 0) {
        velocity = {};
        return;
    }
    auto const scale = reduced / speed;
    velocity.x = scale * velocity.x;
    velocity.y = scale * velocity.y;
    velocity.z = scale * velocity.z;
}

void PlayerWalkView::update_platform_heading(engine::Matrix4x3rm<float> const& world, engine::Matrix4x3rm<float> const& inverse_world) {
    auto const heading = HALF_PI - yaw;
    auto const heading_sine = std::sin(heading);
    auto const heading_cosine = std::cos(heading);
    auto const pitch_cosine = std::cos(pitch);
    auto const forward_x = pitch_cosine * heading_cosine;
    auto const forward_z = heading_sine * -pitch_cosine;
    auto squared_length = forward_x * forward_x + 0.0f;
    squared_length = forward_z * forward_z + squared_length;
    auto const length = std::sqrt(squared_length);
    auto const clear_platform_direction = [this] {
        platform_direction = {};
        platform_yaw = 0;
    };
    if (length < MINIMUM_LENGTH) {
        clear_platform_direction();
        return;
    }
    auto const inverse_length = 1.0f / length;
    engine::Vector3<float> const normalized = {.x = forward_x * inverse_length, .y = 0.0f * inverse_length, .z = forward_z * inverse_length};
    if (length < MINIMUM_HEADING_LENGTH) {
        clear_platform_direction();
        return;
    }
    platform_direction = inverse_world.rotate_vector(normalized);
    auto const direction_length = std::sqrt(platform_direction.x * platform_direction.x + platform_direction.y * platform_direction.y +
                                            platform_direction.z * platform_direction.z);
    if (direction_length < MINIMUM_HEADING_LENGTH) {
        clear_platform_direction();
        return;
    }
    auto const world_direction = world.rotate_vector(platform_direction);
    platform_yaw = std::atan2(-world_direction.x, -world_direction.z);
}

void PlayerWalkView::update(float time_step, std::int32_t sub_step_index, std::int32_t, bool ignore_input) {
    auto const heading = HALF_PI - yaw;
    auto const heading_sine = std::sin(heading);
    auto const heading_cosine = std::cos(heading);
    auto const pitch_sine = std::sin(pitch);
    auto const pitch_cosine = std::cos(pitch);
    auto const roll_sine = std::sin(roll);
    auto const roll_cosine = std::cos(roll);
    forward.x = pitch_cosine * heading_cosine;
    forward.y = pitch_sine;
    forward.z = heading_sine * -pitch_cosine;
    right.x = pitch_sine * roll_sine * heading_cosine + heading_sine * roll_cosine;
    right.y = pitch_cosine * -roll_sine;
    right.z = roll_sine * -pitch_sine * heading_sine + heading_cosine * roll_cosine;
    auto const head_mounted_display = head_mounted_mode();
    auto const comfort = settings()->vr_comfort4;
    auto const clear_input = [this] {
        input_forward = 0;
        input_right = 0;
        input_vertical = 0;
        move_speed = 0;
        move_speed_class = MoveSpeedClass::slow;
    };
    auto const keyboard_factor = [] {
        if (fast_view_movement && !slow_view_movement) {
            return 3.0f;
        }
        if (!fast_view_movement && slow_view_movement) {
            return 1.0f;
        }
        return 2.0f;
    };
    auto const apply_input = [&](float slow_speed, float normal_speed, float fast_speed) {
        auto const& movement = view_movement_input();
        auto const factor = stick_view_movement ? 1.0f : keyboard_factor();
        engine::Vector3<float> const input = {.x = movement.x * factor, .y = movement.y * factor, .z = movement.z * factor};
        auto const length = std::sqrt(input.x * input.x + input.y * input.y + input.z * input.z);
        if (ignore_input || length < MINIMUM_LENGTH) {
            clear_input();
            return;
        }
        if (length >= 2.0f) {
            auto const blend = std::clamp(length - 2.0f, 0.0f, 1.0f);
            move_speed = normal_speed * (1.0f - blend) + blend * fast_speed;
            move_speed_class = MoveSpeedClass::fast;
        } else if (length >= 1.0f) {
            auto const blend = std::clamp(length - 1.0f, 0.0f, 1.0f);
            move_speed = slow_speed * (1.0f - blend) + blend * normal_speed;
            move_speed_class = MoveSpeedClass::normal;
        } else {
            move_speed = length * slow_speed;
            move_speed_class = MoveSpeedClass::slow;
        }
        input_vertical = input.y / length * INPUT_SCALE;
        input_forward = input.z / length * -INPUT_SCALE;
        input_right = input.x / length * INPUT_SCALE;
    };
    if (mode == PlayerWalkMode::walking) {
        if (has_flag(state, WalkState::probing_ground)) {
            auto const lowest = position.y + EYE_TO_FOOT_OFFSET;
            auto offset = GROUND_PROBE_STEP;
            for (;;) {
                engine::Vector3<float> const probe = {.x = position.x, .y = offset + lowest, .z = position.z};
                engine::Vector3<float> snapped;
                if (ViewOrigin::snap_to_ground(probe, false, snapped, 0.0f)) {
                    if (!(std::fabs(snapped.y - probe.y) < 0.003f)) {
                        auto const lowered = snapped.y + -EYE_TO_FOOT_OFFSET;
                        if (lowered > position.y + GROUND_PROBE_LIFT) {
                            position.x = snapped.x;
                            position.z = snapped.z;
                            position.y = lowered + GROUND_PROBE_LIFT;
                            break;
                        }
                    }
                }
                offset = offset + GROUND_PROBE_STEP;
                if (!(offset < 1.76f)) {
                    break;
                }
            }
            state = state & ~WalkState::probing_ground;
        }
        if (head_mounted_display) {
            apply_input(blended(comfort, 0.25f, 0.75f), blended(comfort, 0.5f, 1.5f), (1.0f - comfort) * 7.0f + (comfort + comfort));
        } else {
            apply_input(0.75f, 1.5f, 7.0f);
        }
    } else if (mode == PlayerWalkMode::flying) {
        if (head_mounted_display) {
            apply_input(blended(comfort, 2.5f, 10.0f), blended(comfort, 4.0f, 20.0f), (1.0f - comfort) * 50.0f + comfort * 8.0f);
        } else {
            apply_input(10.0f, 20.0f, 50.0f);
        }
    } else {
        move_speed = 0;
        mode = PlayerWalkMode::locked;
        move_speed_class = MoveSpeedClass::slow;
        input_forward = 0;
        input_right = 0;
    }
    if (sub_step_index == 0) {
        follow_platform();
    }
    auto const total = static_cast<double>(time_step);
    if (total > MAXIMUM_STEP_DURATION) {
        auto const count = static_cast<std::int32_t>(std::fmin(std::ceil(total / MAXIMUM_STEP_DURATION), 2147483646.0));
        if (count >= 1) {
            auto const slice = static_cast<float>(total / static_cast<double>(count));
            for (std::int32_t index = 0; index != count; ++index) {
                step(slice, index);
            }
        }
    } else {
        step(time_step, 0);
    }
    apply_head_matrix();
}

namespace {
constexpr WalkState recovery_state = WalkState::landing_pending | WalkState::landed_hard;

constexpr WalkState standing_on_ground_states = WalkState::grounded | WalkState::ground_contact;

constexpr auto JUMP_THRESHOLD = 10.0f;

constexpr auto PROBE_STEP_AHEAD = 0.8f;

engine::Vector3<float> unit_or_zero(engine::Vector3<float> const& vector, float& length) {
    length = std::sqrt(vector.z * vector.z + (vector.x * vector.x + vector.y * vector.y));
    if (length < MINIMUM_LENGTH) {
        length = 0.0f;
        return {};
    }
    auto const inverse = 1.0f / length;
    return {.x = vector.x * inverse, .y = vector.y * inverse, .z = vector.z * inverse};
}
}

float PlayerWalkView::input_speed() const {
    auto const magnitude_vertical = std::fabs(input_vertical);
    auto const magnitude_forward = std::fabs(input_forward);
    auto const magnitude_right = std::fabs(input_right);
    auto const sideways = magnitude_right < magnitude_vertical ? magnitude_vertical : magnitude_right;
    auto const largest = magnitude_forward < sideways ? sideways : magnitude_forward;
    if (largest == 0.0f) {
        return 0.0f;
    }
    auto const squared_right = input_right * input_right;
    auto const length = std::sqrt(input_vertical * input_vertical + (input_forward * input_forward + squared_right));
    auto const scaled = largest * move_speed;
    return scaled / (length * 127.0f);
}

void PlayerWalkView::project_off_ground(engine::Vector3<float> const& normal) {
    auto const along = engine::fused_dot(velocity, normal);
    velocity = clipped(velocity, normal, overbounce(along));
}

void PlayerWalkView::configure_collision_box() {
    WalkSweepHit probe_hit;
    probe_hit.surface = WalkSurface{};
    collision_maximum_offset.z = 0.14f;
    collision_minimum_offset = {.x = -0.14f, .y = -0.88f, .z = -0.14f};
    collision_maximum_offset.x = 0.14f;
    float maximum_height;
    float new_eye_height;
    if (mode == PlayerWalkMode::restricted) {
        maximum_height = -0.21f;
        new_eye_height = -0.43f;
    } else {
        auto standing = true;
        if (input_vertical < 0) {
            state = state | WalkState::crouching;
            standing = false;
        } else if (has_flag(state, WalkState::crouching)) {
            collision_maximum_offset.y = 0.88f;
            sweep_box(probe_hit, position, position);
            state = state & ~WalkState::crouching;
        }
        maximum_height = standing ? 0.88f : 0.4f;
        new_eye_height = standing ? 0.71f : 0.23f;
    }
    collision_maximum_offset.y = maximum_height;
    eye_height = new_eye_height;
}

void PlayerWalkView::settle_landing_recovery(float time_step) {
    if (landing_recovery_time == 0) {
        return;
    }
    landing_recovery_time = landing_recovery_time - time_step;
    if (!(landing_recovery_time > 0)) {
        state = state & ~recovery_state;
        landing_recovery_time = 0;
    }
}

void PlayerWalkView::move_flying(WalkStepContext& context) {
    configure_collision_box();
    apply_friction(context);
    auto const speed = input_speed();
    engine::Vector3<float> wish;
    if (speed != 0) {
        wish = wish_displacement(speed, context, true);
    }
    float length;
    auto const direction = unit_or_zero(wish, length);
    auto const head_mounted_display = context.head_mounted_display_present;
    float acceleration = 8.0f;
    if (head_mounted_display) {
        auto const comfort = settings()->vr_comfort3;
        acceleration = comfort == 1.0f ? 0.0f : blended(comfort, 100.0f, 16.0f);
    }
    accelerate_toward(context.time_step, direction, length, head_mounted_display, acceleration);
    move_colliding(context, false);
    settle_landing_recovery(context.time_step);
}

void PlayerWalkView::move_along_ground(WalkStepContext& context) {
    if (landing_recovery_time == 0 && context.ground_state == 2) {
        auto const forward_length = std::sqrt(context.forward.z * context.forward.z + (context.forward.x * context.forward.x + 0.0f));
        engine::Vector3<float> ahead;
        if (!(forward_length < MINIMUM_LENGTH)) {
            auto const inverse = 1.0f / forward_length;
            auto const unit_x = context.forward.x * inverse;
            auto const unit_y = inverse * 0.0f;
            auto const unit_z = context.forward.z * inverse;
            ahead = {.x = unit_x * PROBE_STEP_AHEAD, .y = unit_y * PROBE_STEP_AHEAD, .z = unit_z * PROBE_STEP_AHEAD};
        }
        engine::Vector3<float> probe = {.x = ahead.x + position.x, .y = (ahead.y + position.y) + 0.1f, .z = ahead.z + position.z};
        if (probe.y < 0 && Park::instance() != nullptr) {
            std::int32_t index;
            float strength;
            Park::instance()->find_sound_environment(0, probe, index, strength);
        }
    }
    apply_friction(context);
    auto const speed = input_speed();
    engine::Vector3<float> wish = {.x = 0.0f, .y = -0.2f, .z = 0.0f};
    if (speed != 0) {
        wish = wish_displacement(speed, context, true);
    }
    float wish_length;
    auto const direction = unit_or_zero(wish, wish_length);
    auto const cap = move_speed * 0.5f;
    auto const limit = wish_length > cap ? cap : wish_length;
    auto const along = engine::fused_dot(direction, velocity);
    auto const room = limit - along;
    if (!(room <= 0)) {
        auto const scaled_time = context.time_step * 4.0f;
        auto step = limit * scaled_time;
        if (step > room) {
            step = room;
        }
        auto const added_x = direction.x * step;
        auto const added_y = direction.y * step;
        auto const added_z = direction.z * step;
        velocity = {.x = velocity.x + added_x, .y = velocity.y + added_y, .z = velocity.z + added_z};
    }
    if (has_flag(state, WalkState::ground_contact)) {
        auto const& normal = context.ground_hit.plane.normal;
        auto const distance = engine::fused_dot(velocity, normal);
        if (distance < 0) {
            auto const speed_before = std::sqrt(velocity.z * velocity.z + (velocity.x * velocity.x + velocity.y * velocity.y));
            auto const scaled = distance * 1.001f;
            float redirected_length;
            auto const redirected = unit_or_zero(clipped(velocity, normal, scaled), redirected_length);
            velocity = {.x = speed_before * redirected.x, .y = speed_before * redirected.y, .z = speed_before * redirected.z};
        }
    }
    slide_move(context, false);
}

void PlayerWalkView::move_jumping(WalkStepContext& context) {
    if (!(input_vertical < JUMP_THRESHOLD)) {
        if (!has_flag(state, WalkState::jumping)) {
            state = state | WalkState::jumping;
            velocity.y = 4.0f;
            if (platform_entity != 0) {
                state = state & ~standing_on_ground_states;
                WalkSurface const no_surface{};
                change_platform(0, 0, &no_surface);
            }
            if (context.ground_state < 2) {
                move_in_air(context);
            } else {
                move_along_ground(context);
            }
            return;
        }
        input_vertical = 0;
    }
    apply_friction(context);
    auto const speed = input_speed();
    auto const& normal = context.ground_hit.plane.normal;
    auto const forward_flat = engine::Vector3<float>{.x = context.forward.x, .y = 0.0f, .z = context.forward.z};
    auto const right_flat = engine::Vector3<float>{.x = context.right.x, .y = 0.0f, .z = context.right.z};
    auto const forward_projected = clipped(forward_flat, normal, overbounce(engine::fused_dot(forward_flat, normal)));
    auto const right_projected = clipped(right_flat, normal, overbounce(engine::fused_dot(right_flat, normal)));
    context.forward = engine::normalized(forward_projected);
    context.right = engine::normalized(right_projected);
    auto const wish = wish_displacement(1.0f, context, false);
    float wish_length;
    auto const direction = unit_or_zero(wish, wish_length);
    auto limited_speed = speed * wish_length;
    if (has_flag(state, WalkState::crouching)) {
        auto const crouch_cap = move_speed * 0.5f;
        if (limited_speed > crouch_cap) {
            limited_speed = crouch_cap;
        }
    }
    if (context.ground_state != 0) {
        auto const third = static_cast<float>(static_cast<double>(context.ground_state) / 3.0);
        auto const factor = static_cast<float>(static_cast<double>(third) * -0.5 + 1.0);
        auto const ground_cap = move_speed * factor;
        if (limited_speed > ground_cap) {
            limited_speed = ground_cap;
        }
    }
    auto const slippery = has_flag(context.ground_hit.surface.flags, SurfaceFlag::slippery);
    auto acceleration = slippery ? 1.0f : 10.0f;
    auto const head_mounted_display = context.head_mounted_display_present;
    if (head_mounted_display) {
        auto const comfort = settings()->vr_comfort3;
        acceleration = 0.0f;
        if (!(comfort == 1.0f)) {
            acceleration = blended(comfort, 100.0f, 20.0f);
        }
    }
    accelerate_toward(context.time_step, direction, limited_speed, head_mounted_display, acceleration);
    if (slippery) {
        velocity.y = static_cast<float>(units::acceleration(-1.0)) * context.time_step + velocity.y;
    }
    auto const before = velocity;
    project_off_ground(normal);
    auto const agreement = velocity.z * before.z + (velocity.x * before.x + before.y * velocity.y);
    if (agreement > 0) {
        auto const speed_before = std::sqrt(before.z * before.z + (before.x * before.x + before.y * before.y));
        float projected_length;
        auto const unit = unit_or_zero(velocity, projected_length);
        velocity = {.x = speed_before * unit.x, .y = speed_before * unit.y, .z = speed_before * unit.z};
    }
    if (velocity.x != 0 || velocity.z != 0) {
        move_colliding(context, false);
    }
}

void PlayerWalkView::move_in_air(WalkStepContext& context) {
    apply_friction(context);
    auto const speed = input_speed();
    auto const forward_x = context.forward.x;
    auto const forward_z = context.forward.z;
    auto const forward_length = std::sqrt(forward_z * forward_z + (forward_x * forward_x + 0.0f));
    float flat_forward_x = 0.0f;
    float flat_forward_z = 0.0f;
    if (forward_length < MINIMUM_LENGTH) {
        context.forward.x = 0;
        context.forward.y = 0;
    } else {
        auto const inverse = 1.0f / forward_length;
        flat_forward_x = forward_x * inverse;
        context.forward.x = flat_forward_x;
        context.forward.y = 0.0f * inverse;
        flat_forward_z = forward_z * inverse;
    }
    context.forward.z = flat_forward_z;
    auto const right_x = context.right.x;
    auto const right_z = context.right.z;
    auto const right_length = std::sqrt(right_z * right_z + (right_x * right_x + 0.0f));
    float flat_right_x = 0.0f;
    float flat_right_z = 0.0f;
    if (right_length < MINIMUM_LENGTH) {
        context.right.x = 0;
        context.right.y = 0;
    } else {
        auto const inverse = 1.0f / right_length;
        flat_right_x = right_x * inverse;
        context.right.x = flat_right_x;
        context.right.y = 0.0f * inverse;
        flat_right_z = right_z * inverse;
    }
    context.right.z = flat_right_z;
    auto const sideways_x = input_right * flat_right_x;
    auto const wish_x = flat_forward_x * input_forward + sideways_x;
    auto const sideways_z = input_right * flat_right_z;
    auto const wish_z = flat_forward_z * input_forward + sideways_z;
    auto const wish_length = std::sqrt(wish_z * wish_z + (wish_x * wish_x + 0.0f));
    engine::Vector3<float> direction;
    float length = 0.0f;
    if (!(wish_length < MINIMUM_LENGTH)) {
        auto const inverse = 1.0f / wish_length;
        direction = {.x = wish_x * inverse, .y = inverse * 0.0f, .z = wish_z * inverse};
        length = wish_length;
    }
    auto const target = speed * length;
    auto const along = engine::fused_dot(direction, velocity);
    auto const remaining = target - along;
    if (!(remaining <= 0)) {
        auto step = target * context.time_step;
        if (step > remaining) {
            step = remaining;
        }
        auto const added_x = direction.x * step;
        auto const added_y = direction.y * step;
        auto const added_z = direction.z * step;
        velocity = {.x = velocity.x + added_x, .y = velocity.y + added_y, .z = velocity.z + added_z};
    }
    if (has_flag(state, WalkState::ground_contact)) {
        project_off_ground(context.ground_hit.plane.normal);
    }
    slide_move(context, true);
}

void PlayerWalkView::step(float time_step, std::int32_t) {
    WalkStepContext context;
    context.time_step = time_step;
    context.position = position;
    context.velocity = velocity;
    context.head_mounted_display = engine::head_mounted_display();
    context.head_mounted_display_present = context.head_mounted_display != nullptr;
    context.head_mounted_display_motion = head_mounted_pointer_active || controller_input_active;
    auto const previous_state = state;
    state = previous_state & ~standing_on_ground_states;
    auto const heading = (std::numbers::pi_v<float> / 2) - yaw;
    auto const heading_sine = std::sin(heading);
    auto const heading_cosine = std::cos(heading);
    auto const pitch_sine = std::sin(pitch);
    auto const pitch_cosine = std::cos(pitch);
    auto const roll_sine = std::sin(roll);
    auto const roll_cosine = std::cos(roll);
    context.forward = {.x = pitch_cosine * heading_cosine, .y = pitch_sine, .z = heading_sine * -pitch_cosine};
    context.right = {
        .x = pitch_sine * roll_sine * heading_cosine + heading_sine * roll_cosine,
        .y = pitch_cosine * -roll_sine,
        .z = roll_sine * -pitch_sine * heading_sine + heading_cosine * roll_cosine,
    };
    context.up = {
        .x = roll_cosine * -pitch_sine * heading_cosine + heading_sine * roll_sine,
        .y = pitch_cosine * roll_cosine,
        .z = pitch_sine * roll_cosine * heading_sine + heading_cosine * roll_sine,
    };
    if (input_vertical < JUMP_THRESHOLD) {
        state = previous_state & ~(WalkState::jumping | standing_on_ground_states);
    }
    auto const mode_value = static_cast<std::uint8_t>(mode);
    if (mode == PlayerWalkMode::flying) {
        move_flying(context);
    } else if (mode_value == static_cast<std::uint8_t>(PlayerWalkMode::locked)) {
        input_forward = 0;
        input_right = 0;
        input_vertical = 0;
    } else {
        if (mode_value == static_cast<std::uint8_t>(PlayerWalkMode::restricted)) {
            input_forward = 0;
            input_right = 0;
            input_vertical = 0;
        }
        auto const previous_ground_state = sound_environment_level();
        context.ground_state = previous_ground_state;
        configure_collision_box();
        probe_ground(context);
        if (mode_value == static_cast<std::uint8_t>(PlayerWalkMode::restricted) && has_flag(state, WalkState::grounded)) {
            auto const speed = std::sqrt(velocity.z * velocity.z + (velocity.x * velocity.x + velocity.y * velocity.y));
            auto const excess = speed - 0.54f;
            if (excess <= 0) {
                velocity = {};
            } else {
                engine::Vector3<float> unit;
                if (!(speed < MINIMUM_LENGTH)) {
                    auto const inverse = 1.0f / speed;
                    unit = {.x = velocity.x * inverse, .y = velocity.y * inverse, .z = velocity.z * inverse};
                }
                velocity = {.x = unit.x * excess, .y = unit.y * excess, .z = excess * unit.z};
            }
        }
        settle_landing_recovery(time_step);
        if (has_flag(state, WalkState::landed_hard)) {
            move_colliding(context, true);
            velocity.y = static_cast<float>(units::acceleration(-1.0)) * context.time_step + velocity.y;
            if (velocity.y < 0) {
                state = state & ~recovery_state;
                landing_recovery_time = 0;
            }
        } else if (context.ground_state < 2) {
            if (has_flag(state, WalkState::grounded)) {
                move_jumping(context);
            } else {
                move_in_air(context);
            }
        } else {
            move_along_ground(context);
        }
        probe_ground(context);
        context.ground_state = sound_environment_level();
        advance_steps(context);
        update_step_sounds(context, previous_ground_state);
    }
    if (has_flag(state, WalkState::jumping)) {
        input_vertical = 20.0f;
    }
    if (smoothed_eye_height != eye_height) {
        auto const rate = time_step * 3.0f;
        if (smoothed_eye_height < eye_height) {
            smoothed_eye_height = rate + smoothed_eye_height;
            if (smoothed_eye_height > eye_height) {
                smoothed_eye_height = eye_height;
            }
        } else {
            smoothed_eye_height = smoothed_eye_height - rate;
            if (smoothed_eye_height < eye_height) {
                smoothed_eye_height = eye_height;
            }
        }
    }
    elapsed_time = elapsed_time + static_cast<double>(time_step);
}

namespace {
constexpr auto MINIMUM_FRAME_DURATION = 0x1p-22;

constexpr WalkState ground_contact_states = WalkState::grounded | WalkState::ground_contact;

constexpr WalkState landing_recovery_states = WalkState::landing_pending | WalkState::landed_hard;
}

engine::GameObject* PlayerWalkView::platform_object(engine::IntrusivePointer<engine::RefObject> const& reference) {
    auto* const interface = reference->query_interface(engine::game_object_interface_identifier());
    return static_cast<engine::GameObject*>(const_cast<void*>(interface));
}

void PlayerWalkView::ensure_inverse_world(engine::GameObject* object) {
    if (!object->inverse_world_valid.load(std::memory_order_acquire)) {
        object->update_inverse_world();
    }
}

double PlayerWalkView::platform_frame_duration() {
    auto const* const time = &engine::engine_time();
    return time->frame_duration * static_cast<double>(time->time_factor);
}

bool PlayerWalkView::moved_last_frame(engine::GameObject const* object) {
    return static_cast<std::uint32_t>(engine::rendered_frame_count() - static_cast<std::uint32_t>(object->world_frame)) == 1;
}

bool PlayerWalkView::follow_platform() {
    if (!has_flag(state, WalkState::platform_attached) || platform_entity == 0) {
        return false;
    }
    auto const reference = entity_for_id(platform_entity);
    if (reference == nullptr) {
        return false;
    }
    auto* const object = platform_object(reference);
    if (object == nullptr) {
        return false;
    }
    ensure_inverse_world(object);
    auto const& world = object->world;
    auto const& inverse_world = object->inverse_world;
    auto const world_point = transformed_point(world, platform_local_position);
    if (world_point.x != platform_previous_position.x || world_point.y != platform_previous_position.y ||
        !(world_point.z == platform_previous_position.z)) {
        auto const moved_x = world_point.x - platform_previous_position.x;
        auto const moved_y = world_point.y - platform_previous_position.y;
        auto const moved_z = world_point.z - platform_previous_position.z;
        position.x = moved_x + position.x;
        position.y = moved_y + position.y;
        position.z = moved_z + position.z;
        clamp_to_camera_bounds(position);
        platform_local_position = transformed_point(inverse_world, position);
        platform_previous_position = transformed_point(world, platform_local_position);
    }
    if (platform_direction.x != 0 || platform_direction.y != 0 || platform_direction.z != 0) {
        auto const rotated = world.rotate_vector(platform_direction);
        auto const length = std::sqrt(rotated.z * rotated.z + (rotated.x * rotated.x + 0.0f));
        if (length >= 0.1f) {
            auto const inverse_length = 1.0f / length;
            auto const heading = std::atan2(inverse_length * -rotated.x, inverse_length * -rotated.z);
            auto const difference = static_cast<float>(engine::wrap_radians(static_cast<double>(heading - platform_yaw), true));
            if (difference != 0) {
                yaw = static_cast<float>(engine::wrap_radians(static_cast<double>(yaw - difference), true));
            }
        }
    }
    update_platform_heading(world, inverse_world);
    return true;
}

void PlayerWalkView::play_landing(WalkStepContext const& context) {
    auto const ground_state = context.ground_state;
    if (ground_state == 3) {
        return;
    }
    auto const fall = position.y - context.position.y;
    auto const start_speed = context.velocity.y;
    auto const gravity = static_cast<float>(units::acceleration(-1.0));
    auto squared = fall * (gravity + gravity);
    squared = start_speed * start_speed + squared;
    if (squared < 0) {
        return;
    }
    auto const root = std::sqrt(squared);
    auto const time_to_ground = (-start_speed - root) / gravity;
    auto const impact_speed = time_to_ground * gravity + start_speed;
    auto energy = impact_speed * impact_speed;
    energy = energy * 0.137f;
    auto const doubled = energy + energy;
    energy = !has_flag(state, WalkState::crouching) ? energy : doubled;
    auto const half = energy * 0.5f;
    auto const quarter = energy * 0.25f;
    auto level = ground_state != 2 ? energy : quarter;
    level = ground_state == 1 ? half : level;
    if (level < 1.0f) {
        if (impact_speed < -0.8f) {
            step_distance = 1.0f;
        }
        return;
    }
    if (!has_flag(context.ground_hit.surface.flags, SurfaceFlag::silent_landing)) {
        WalkSurface const no_surface{};
        if (level > 60.0f) {
            play_step_event(6, &no_surface);
        } else if (level > 40.0f) {
            play_step_event(7, &no_surface);
        } else if (level > 7.0f) {
            play_step_event(8, &no_surface);
        } else {
            auto const surface = context.ground_hit.surface;
            play_step_event(9, &surface);
        }
    }
    step_distance = 0.0f;
}

void PlayerWalkView::change_platform(std::int32_t, std::uint32_t platform, WalkSurface const* surface) {
    auto const previous = platform_entity;
    engine::Vector3<float> previous_velocity;
    if (previous != 0 && has_flag(state, WalkState::platform_attached)) {
        auto const reference = entity_for_id(previous);
        if (reference != nullptr) {
            auto* const object = platform_object(reference);
            if (object != nullptr) {
                auto const duration = platform_frame_duration();
                if (duration >= MINIMUM_FRAME_DURATION && moved_last_frame(object)) {
                    auto const current = transformed_point(object->world, platform_local_position);
                    auto const before = transformed_point(object->previous_world, platform_local_position);
                    auto const step = static_cast<float>(duration);
                    previous_velocity = {.x = (current.x - before.x) / step, .y = (current.y - before.y) / step, .z = (current.z - before.z) / step};
                }
            }
        }
    }
    state = state & ~WalkState::platform_attached;
    platform_entity = platform;
    platform_surface = *surface;
    if (platform == 0) {
        if (previous == 0) {
            return;
        }
        velocity.x = previous_velocity.x + velocity.x;
        velocity.y = previous_velocity.y + velocity.y;
        velocity.z = previous_velocity.z + velocity.z;
        return;
    }
    engine::Vector3<float> push;
    {
        auto const reference = entity_for_id(platform);
        auto* const object = reference != nullptr ? platform_object(reference) : nullptr;
        if (object != nullptr) {
            ensure_inverse_world(object);
            platform_local_position = transformed_point(object->inverse_world, position);
            platform_previous_position = position;
            update_platform_heading(object->world, object->inverse_world);
            state = state | WalkState::platform_attached;
            auto const duration = platform_frame_duration();
            if (duration >= MINIMUM_FRAME_DURATION && moved_last_frame(object)) {
                auto const current = transformed_point(object->world, platform_local_position);
                auto const before = transformed_point(object->previous_world, platform_local_position);
                auto const step = static_cast<float>(duration);
                push = {.x = (current.x - before.x) / step, .y = (current.y - before.y) / step, .z = (current.z - before.z) / step};
            }
        }
    }
    if (previous != 0) {
        return;
    }
    auto const length = std::sqrt(velocity.x * velocity.x + velocity.y * velocity.y + velocity.z * velocity.z);
    engine::Vector3<float> direction;
    if (!(length < 0x1p-22f)) {
        auto const inverse_length = 1.0f / length;
        direction = {.x = velocity.x * inverse_length, .y = velocity.y * inverse_length, .z = velocity.z * inverse_length};
    }
    auto alignment = push.x * direction.x + direction.y * push.y;
    alignment = direction.z * push.z + alignment;
    auto const removed = static_cast<float>(static_cast<double>(std::max(alignment, 0.0f)) * 0.99);
    auto const removed_x = direction.x * removed;
    auto const removed_y = direction.y * removed;
    auto const removed_z = direction.z * removed;
    velocity.x = velocity.x - removed_x;
    velocity.y = velocity.y - removed_y;
    velocity.z = velocity.z - removed_z;
}

void PlayerWalkView::probe_ground(WalkStepContext& context) {
    engine::Vector3<float> const probe = {.x = position.x, .y = position.y + -0.0067f, .z = position.z};
    sweep_box(context.ground_hit, position, probe);
    if (context.ground_hit.time == 1.0f) {
        if (platform_entity != 0) {
            state = state & ~ground_contact_states;
            WalkSurface const no_surface{};
            change_platform(0, 0, &no_surface);
        }
        return;
    }
    auto const previous_state = state;
    if (context.ground_hit.plane.normal.y < 0.7f) {
        state = (previous_state & ~ground_contact_states) | WalkState::ground_contact;
        return;
    }
    state = previous_state | ground_contact_states;
    if (has_flag(previous_state, WalkState::landed_hard)) {
        state = state & ~landing_recovery_states;
        landing_recovery_time = 0;
    }
    if (platform_entity == 0) {
        play_landing(context);
        if (context.velocity.y < -5.4f) {
            state = state | WalkState::landing_pending;
            landing_recovery_time = 0.25f;
        }
    }
    if (context.ground_hit.entity == platform_entity) {
        return;
    }
    auto const surface = context.ground_hit.surface;
    change_platform(0, context.ground_hit.entity, &surface);
    state = state & ~WalkState::platform_attached;
    if (platform_entity == 0) {
        return;
    }
    auto const reference = entity_for_id(platform_entity);
    if (reference == nullptr) {
        return;
    }
    auto* const object = platform_object(reference);
    if (object == nullptr) {
        return;
    }
    ensure_inverse_world(object);
    platform_local_position = transformed_point(object->inverse_world, position);
    platform_previous_position = position;
    update_platform_heading(object->world, object->inverse_world);
    state = state | WalkState::platform_attached;
}

namespace {
constexpr auto PENETRATION_LIMIT = 0.1f;

constexpr std::size_t MAXIMUM_CLIP_PLANES = 5;

constexpr int MAXIMUM_BUMPS = 4;

constexpr auto PROBE_DISTANCE = 0.4f;

constexpr auto IMPACT_RECOVERY_TIME = 0.2f;

float propagating_minimum(float value, float limit) {
    if (std::isnan(value)) {
        return value;
    }
    return value < limit ? value : limit;
}

engine::Vector3<float> crease_direction(engine::Vector3<float> const& first, engine::Vector3<float> const& second) {
    engine::Vector3<float> direction;
    engine::cross_dispatched(first, second, direction);
    return engine::normalized(direction);
}
}

bool PlayerWalkView::slide_move(WalkStepContext const& context, bool with_gravity) {
    WalkSweepHit hit;
    hit.surface = WalkSurface{};
    auto const original_x = velocity.x;
    auto const original_z = velocity.z;
    engine::Vector3<float> primary;
    float gravity_velocity_y;
    std::array<engine::Vector3<float>, MAXIMUM_CLIP_PLANES> planes;
    std::int32_t count = 0;
    if (with_gravity) {
        auto const accelerated_y = static_cast<float>(units::acceleration(-1.0)) * context.time_step + velocity.y;
        velocity.y = (velocity.y + accelerated_y) * 0.5f;
        gravity_velocity_y = accelerated_y;
        primary = {.x = original_x, .y = accelerated_y, .z = original_z};
        if (has_flag(state, WalkState::ground_contact)) {
            auto const along = engine::fused_dot(velocity, context.ground_hit.plane.normal);
            velocity = clipped(velocity, context.ground_hit.plane.normal, overbounce(along));
            planes[0] = context.ground_hit.plane.normal;
            count = 1;
        }
    } else {
        gravity_velocity_y = velocity.y;
        primary = {};
        if (has_flag(state, WalkState::ground_contact)) {
            planes[0] = context.ground_hit.plane.normal;
            count = 1;
        }
    }
    planes[count] = engine::normalized(velocity);
    ++count;
    auto remaining_time = context.time_step;
    auto bumps = 0;
    while (true) {
        auto const scaled_x = velocity.x * remaining_time;
        auto const scaled_y = velocity.y * remaining_time;
        auto const scaled_z = remaining_time * velocity.z;
        engine::Vector3<float> const destination = {.x = scaled_x + position.x, .y = scaled_y + position.y, .z = scaled_z + position.z};
        sweep_box(hit, position, destination);
        auto const time = hit.time;
        if (time > 0) {
            position = hit.position;
        }
        if (time == 1.0f) {
            break;
        }
        if (count > MAXIMUM_BUMPS) {
            velocity = {};
            return true;
        }
        auto const& normal = hit.plane.normal;
        auto repeated = false;
        for (std::int32_t index = 0; index < count; ++index) {
            if (engine::fused_dot(normal, planes[index]) > 0.99f) {
                repeated = true;
                break;
            }
        }
        if (repeated) {
            velocity = {.x = normal.x + velocity.x, .y = normal.y + velocity.y, .z = normal.z + velocity.z};
        } else {
            planes[count] = normal;
            auto const new_count = count + 1;
            count = new_count;
            for (std::int32_t index = 0; index < new_count; ++index) {
                auto const distance = engine::fused_dot(velocity, planes[index]);
                if (distance >= PENETRATION_LIMIT) {
                    continue;
                }
                auto const& blocking = planes[index];
                auto clipped_velocity = clipped(velocity, blocking, overbounce(distance));
                auto clipped_primary = clipped(primary, blocking, overbounce(engine::fused_dot(primary, blocking)));
                auto const saved_primary = primary;
                for (std::int32_t other = 0; other < new_count; ++other) {
                    if (other == index) {
                        continue;
                    }
                    auto const& second = planes[other];
                    auto const other_distance = engine::fused_dot(clipped_velocity, second);
                    if (other_distance >= PENETRATION_LIMIT) {
                        continue;
                    }
                    clipped_velocity = clipped(clipped_velocity, second, overbounce(other_distance));
                    auto const primary_bounce = overbounce(engine::fused_dot(clipped_primary, second));
                    if (engine::fused_dot(clipped_velocity, blocking) >= 0.0f) {
                        clipped_primary = clipped(clipped_primary, second, primary_bounce);
                        continue;
                    }
                    auto const first_crease = crease_direction(blocking, second);
                    auto const second_crease = crease_direction(blocking, second);
                    auto const along_velocity = engine::fused_dot(first_crease, velocity);
                    engine::Vector3<float> const creased_velocity = {
                        .x = first_crease.x * along_velocity,
                        .y = first_crease.y * along_velocity,
                        .z = first_crease.z * along_velocity,
                    };
                    auto const along_primary = engine::fused_dot(second_crease, saved_primary);
                    engine::Vector3<float> const creased_primary = {
                        .x = second_crease.x * along_primary,
                        .y = second_crease.y * along_primary,
                        .z = second_crease.z * along_primary,
                    };
                    for (std::int32_t third = 0; third < new_count; ++third) {
                        if (third == index || third == other) {
                            continue;
                        }
                        if (!(engine::fused_dot(creased_velocity, planes[third]) >= PENETRATION_LIMIT)) {
                            velocity = {};
                            return true;
                        }
                    }
                    clipped_velocity = creased_velocity;
                    clipped_primary = creased_primary;
                }
                velocity = clipped_velocity;
                primary = clipped_primary;
                break;
            }
        }
        remaining_time = -remaining_time * time + remaining_time;
        ++bumps;
        if (bumps == MAXIMUM_BUMPS) {
            bumps = 1;
            break;
        }
    }
    if (with_gravity) {
        velocity = primary;
    }
    if (landing_recovery_time != 0) {
        velocity = {.x = original_x, .y = gravity_velocity_y, .z = original_z};
    }
    return bumps != 0;
}

void PlayerWalkView::move_colliding(WalkStepContext const& context, bool with_gravity) {
    WalkSweepHit hit;
    hit.surface = WalkSurface{};
    auto const start = position;
    auto const start_velocity = velocity;
    if (!slide_move(context, with_gravity)) {
        return;
    }
    engine::Vector3<float> probe = start;
    probe.y = start.y + -PROBE_DISTANCE;
    sweep_box(hit, start, probe);
    if (velocity.y > 0) {
        if (hit.time == 1.0f) {
            return;
        }
        if (hit.plane.normal.y < 0.7f) {
            return;
        }
    }
    probe = start;
    probe.y = start.y + PROBE_DISTANCE;
    sweep_box(hit, start, probe);
    auto const rise = hit.position.y - start.y;
    position = hit.position;
    velocity = start_velocity;
    slide_move(context, with_gravity);
    probe = position;
    probe.y = position.y - rise;
    sweep_box(hit, position, probe);
    position = hit.position;
    if (hit.time < 1.0f) {
        auto const& normal = hit.plane.normal;
        auto const along = engine::fused_dot(velocity, normal);
        velocity = clipped(velocity, normal, overbounce(along));
    }
    auto const step_height = position.y - start.y;
    if (!(step_height > 0.055f)) {
        return;
    }
    float base;
    if (step_height < 0.16499999f) {
        base = 0.11f;
    } else if (step_height < 0.275f) {
        base = 0.22f;
    } else if (step_height < 0.385f) {
        base = 0.32999998f;
    } else {
        base = 0.44f;
    }
    auto const elapsed = static_cast<float>(elapsed_time - impact_start_time);
    float depth;
    if (!(elapsed < IMPACT_RECOVERY_TIME)) {
        depth = base;
    } else {
        auto const remaining_fraction = (IMPACT_RECOVERY_TIME - elapsed) / IMPACT_RECOVERY_TIME;
        auto const scaled = remaining_fraction * impact_depth;
        depth = scaled + base;
    }
    impact_depth = propagating_minimum(depth, 0.87f);
    impact_start_time = elapsed_time;
}

namespace {
float step_volume(float speed) {
    auto const scaled = (std::fabs(speed) + -1.5f) / 3.0f;
    auto const fraction = scaled > 0 ? std::fmin(scaled, 1.0f) : 0.0f;
    return 0.4f * (1.0f - fraction) + 0.7f * fraction;
}
}

void PlayerWalkView::play_step_sound() {
    auto* const setup = step_sounds.get();
    if (setup == nullptr) {
        return;
    }
    auto const index = next_step_sound_index();
    auto* const sound = step_sounds->sounds[static_cast<std::size_t>(index)].get();
    if (sound == nullptr) {
        return;
    }
    sound->play(step_volume(move_speed));
}

void PlayerWalkView::play_step_event(std::int32_t kind, WalkSurface const* surface) {
    auto const play_bounce = [this](float height) {
        bounce_height = height;
        bounce_start_time = elapsed_time;
        if (bounce_sound == nullptr) {
            return;
        }
        engine::SoundLayer* lock = nullptr;
        engine::SoundLayer::instance()->play(lock, bounce_sound.get(), false);
        if (lock != nullptr) {
            lock->unlock();
        }
    };
    if (kind >= 2 && kind <= 5) {
        auto const since_impact = static_cast<float>(elapsed_time - impact_start_time);
        auto depth = 0.0f;
        if (since_impact < IMPACT_DURATION) {
            depth = (IMPACT_DURATION - since_impact) / IMPACT_DURATION * impact_depth;
        }
        auto const added = static_cast<float>(kind - 1) * 0.11f;
        impact_depth = std::min(added + depth, 0.87f);
        impact_start_time = elapsed_time;
        return;
    }
    if (kind == 6) {
        play_bounce(-0.65f);
        return;
    }
    if (kind == 7) {
        play_bounce(-0.43f);
        return;
    }
    if (kind == 8) {
        play_bounce(-0.216f);
        return;
    }
    if (kind == 9) {
        if (has_flag(surface->flags, SurfaceFlag::silent_step)) {
            return;
        }
        auto material = static_cast<std::int32_t>(surface->material);
        if (material == 0) {
            if (ground_step_sounds == nullptr) {
                return;
            }
            material = ground_step_sounds->material;
            if (material == 0) {
                return;
            }
        }
        auto const setup = engine::FootStepSoundSetup::for_material(material);
        if (setup == nullptr) {
            return;
        }
        auto const index = next_step_sound_index();
        auto* const sound = setup->sounds[static_cast<std::size_t>(index)].get();
        if (sound == nullptr) {
            return;
        }
        sound->play(step_volume(move_speed));
        return;
    }
    if (kind == 10 || (kind >= 12 && kind <= 15)) {
        play_step_sound();
    }
}

void PlayerWalkView::trigger_step_sound(std::int32_t step_kind, std::int32_t ground_state, WalkSurface const* surface) {
    if (ground_state == 1) {
        play_step_sound();
        return;
    }
    if (ground_state != 0 || step_kind == 0) {
        return;
    }
    auto const copied_surface = *surface;
    play_step_event(9, &copied_surface);
}

void PlayerWalkView::update_step_sounds(WalkStepContext const& context, std::int32_t previous_ground_state) {
    auto const ground_state = context.ground_state;
    if ((previous_ground_state != 0) != (ground_state != 0) && step_sounds != nullptr) {
        play_step_sound();
    }
    if ((previous_ground_state == 3) != (ground_state == 3) && step_sounds != nullptr) {
        play_step_sound();
    }
}

void PlayerWalkView::advance_steps(WalkStepContext const& context) {
    step_speed = std::sqrt(velocity.x * velocity.x + velocity.z * velocity.z);
    if (platform_entity == 0) {
        return;
    }
    if (!(input_forward != 0 || input_right != 0)) {
        return;
    }
    auto const previous_state = state;
    auto step_kind = false;
    auto rate = 2.0f;
    if (!has_flag(previous_state, WalkState::crouching)) {
        rate = move_speed_class == MoveSpeedClass::slow ? 0.75f : (move_speed_class > MoveSpeedClass::normal ? 2.9f : 1.85f);
        step_kind = move_speed_class != MoveSpeedClass::slow;
    }
    auto const increment = rate * context.time_step;
    auto const phase = step_phase + increment;
    step_phase = phase;
    if (phase > 1.0f) {
        state = previous_state ^ WalkState::mirrored_step;
        step_phase = engine::fractional_part(phase);
    }
    auto const distance = increment + step_distance;
    step_distance = distance;
    if (!(distance >= 1.0f)) {
        return;
    }
    step_distance = engine::fractional_part(distance);
    auto const surface = context.ground_hit.surface;
    trigger_step_sound(step_kind, context.ground_state, &surface);
}

void PlayerWalkView::play_platform_step_sound() {
    if (mode != PlayerWalkMode::walking || platform_entity == 0) {
        return;
    }
    auto const level = sound_environment_level();
    auto const surface = platform_surface;
    trigger_step_sound(1, level, &surface);
}

namespace {
constexpr std::size_t PATH_BUFFER_SIZE = 0x100;

void fill_sound_paths(std::array<engine::FilePath, engine::FOOT_STEP_SOUND_COUNT>& paths, char const* format) {
    for (std::int32_t index = 0; index < engine::FOOT_STEP_SOUND_COUNT; ++index) {
        std::array<char, PATH_BUFFER_SIZE> name;
        std::snprintf(name.data(), name.size(), format, index + 1);
        paths[static_cast<std::size_t>(index)].set_text(name.data());
    }
}
}

void PlayerWalkView::load_foot_step_sounds(engine::JobState& job) {
    std::array<engine::FilePath, engine::FOOT_STEP_SOUND_COUNT> paths;
    fill_sound_paths(paths, "base:data/sounds/walk/step%d.wav");
    ground_step_sounds.reset();
    ground_step_sounds = engine::foot_step_sound_setup(engine::FOOT_STEP_SOUND_COUNT, paths.data());
    fill_sound_paths(paths, "base:data/sounds/walk/splash%d.wav");
    step_sounds.reset();
    step_sounds = engine::foot_step_sound_setup(engine::FOOT_STEP_SOUND_COUNT, paths.data());
    bounce_sound.reset();
    auto* const layer = engine::SoundLayer::instance();
    {
        engine::FilePath const path("base:data/sounds/walk/land.wav");
        bounce_sound = layer->get_static_sound_from_file(job, path, engine::SoundLoadOption{});
    }
    if (bounce_sound == nullptr) {
        return;
    }
    engine::SoundLayer* lock = nullptr;
    layer->set_relative(lock, bounce_sound.get(), true);
    if (lock != nullptr) {
        lock->unlock();
    }
}

namespace {
constexpr auto HORIZONTAL_LIMIT = 768.0f;

constexpr auto UPPER_LIMIT = 500.0f;

constexpr auto LOWER_LIMIT = -50.0f;

struct BoundsHit {
    float time = 1.0f;
    engine::Vector3<float> normal;
    float offset = 0;

    void clip_upper_face(float limit, float coordinate, float motion, engine::Vector3<float> const& face_normal, float face_offset) {
        float hit_time = 0;
        if (!(coordinate > limit)) {
            auto const destination = coordinate + motion;
            if (!(destination > limit)) {
                return;
            }
            hit_time = (limit - coordinate) / motion;
        }
        if (!(hit_time < time)) {
            return;
        }
        *this = {.time = hit_time, .normal = face_normal, .offset = face_offset};
    }

    void clip_lower_face(float limit, float coordinate, float motion, engine::Vector3<float> const& face_normal, float face_offset) {
        float hit_time = 0;
        if (!(coordinate < limit)) {
            auto const destination = coordinate + motion;
            if (!(destination < limit)) {
                return;
            }
            hit_time = (limit - coordinate) / motion;
        }
        if (!(hit_time < time)) {
            return;
        }
        *this = {.time = hit_time, .normal = face_normal, .offset = face_offset};
    }
};
}

void PlayerWalkView::sweep_box(WalkSweepHit& hit, engine::Vector3<float> const& start, engine::Vector3<float> const& end) const {
    engine::SceneQuery query(std::numeric_limits<float>::max());
    engine::Vector3<float> const minimum = {
        .x = start.x + collision_minimum_offset.x,
        .y = start.y + collision_minimum_offset.y,
        .z = start.z + collision_minimum_offset.z,
    };
    engine::Vector3<float> const maximum = {
        .x = start.x + collision_maximum_offset.x,
        .y = start.y + collision_maximum_offset.y,
        .z = start.z + collision_maximum_offset.z,
    };
    engine::Vector3<float> const motion = {.x = end.x - start.x, .y = end.y - start.y, .z = end.z - start.z};
    engine::AxisAlignedBoundingBox box;
    box.set_from_minimum_and_maximum(minimum, maximum);
    auto const collides = mode != PlayerWalkMode::flying || settings()->fly_view_clip;
    query.reset(1.0f);
    query.mode = engine::SceneQueryMode::skip_non_solid;
    engine::AlignedSweep const sweep = {.box = box, .direction = motion};
    auto const hit_scene = collides && engine::query_scene_aligned(&sweep, &query);
    auto const place_at = [&](float time) {
        auto const scaled_z = time * motion.z;
        auto const scaled_x = motion.x * time;
        auto const scaled_y = motion.y * time;
        hit.position = {.x = scaled_x + start.x, .y = scaled_y + start.y, .z = scaled_z + start.z};
    };
    if (hit_scene) {
        hit.time = query.distance;
        place_at(hit.time);
        hit.entity = static_cast<std::uint32_t>(query.hit_entity_id);
        hit.plane = query.hit_plane;
        if (query.hit_object != nullptr) {
            auto const word = static_cast<std::uint32_t>(query.hit_object->triangle_foot_step_material_mask(query.hit_index).value);
            hit.surface = WalkSurface{.flags = static_cast<SurfaceFlag>(word & 0x7u), .material = (word >> 3) & 0xffu};
        } else {
            hit.surface = WalkSurface{};
        }
    } else {
        hit.plane = {};
        hit.position = end;
        hit.time = 1.0f;
        hit.surface = WalkSurface{};
        hit.entity = 0;
    }
    BoundsHit best;
    best.clip_upper_face(HORIZONTAL_LIMIT, maximum.x, motion.x, {.x = -1.0f, .y = 0.0f, .z = 0.0f}, HORIZONTAL_LIMIT);
    best.clip_lower_face(-HORIZONTAL_LIMIT, minimum.x, motion.x, {.x = 1.0f, .y = 0.0f, .z = 0.0f}, HORIZONTAL_LIMIT);
    best.clip_upper_face(UPPER_LIMIT, maximum.y, motion.y, {.x = 0.0f, .y = -1.0f, .z = 0.0f}, UPPER_LIMIT);
    best.clip_lower_face(LOWER_LIMIT, minimum.y, motion.y, {.x = 0.0f, .y = 1.0f, .z = 0.0f}, -LOWER_LIMIT);
    best.clip_upper_face(HORIZONTAL_LIMIT, maximum.z, motion.z, {.x = 0.0f, .y = 0.0f, .z = -1.0f}, HORIZONTAL_LIMIT);
    best.clip_lower_face(-HORIZONTAL_LIMIT, minimum.z, motion.z, {.x = 0.0f, .y = 0.0f, .z = 1.0f}, HORIZONTAL_LIMIT);
    if (best.time < hit.time) {
        hit.surface = WalkSurface{};
        auto const* const scene = engine::get_render_scene();
        hit.entity = static_cast<std::uint32_t>(scene == nullptr ? 0 : static_cast<engine::Entity const*>(scene)->entity_id);
        hit.time = best.time;
        hit.plane = {.normal = best.normal, .offset = best.offset};
        place_at(best.time);
    }
}
}
