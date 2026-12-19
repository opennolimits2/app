#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/track_position.hpp"
#include "nolimits/various_types.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace engine {
struct FootStepSoundSetup;
struct SoundPlayHandle;
}

namespace nolimits {
struct PlayerWalkView : PlayView {
    PlayerWalkMode mode = PlayerWalkMode::walking;
    engine::Matrix4x3rm<float> matrix;
    WalkState state = {};
    float pitch = 0;
    float yaw = 0;
    float roll = 0;
    engine::Vector3<float> position;
    engine::Vector3<float> velocity;
    float eye_height = 0;
    float move_speed = 0;
    float landing_recovery_time = 0;
    std::uint32_t platform_entity = 0;
    WalkSurface platform_surface;
    engine::Vector3<float> platform_local_position;
    engine::Vector3<float> platform_previous_position;
    engine::Vector3<float> platform_direction;
    float platform_yaw = 0;
    float step_distance = 0;
    float step_phase = 0;
    float input_vertical = 0;
    float input_forward = 0;
    float input_right = 0;
    engine::LinearCongruentialRandom step_random;
    std::int32_t step_sound_index = 0;
    engine::Vector3<float> collision_minimum_offset;
    engine::Vector3<float> collision_maximum_offset;
    float step_speed = 0;
    double elapsed_time = 0;
    double impact_start_time = 0;
    double bounce_start_time = 0;
    MoveSpeedClass move_speed_class = MoveSpeedClass::slow;
    float smoothed_eye_height = 0;
    float impact_depth = 0;
    float bounce_height = 0;
    engine::Vector3<float> forward;
    engine::Vector3<float> right;
    std::shared_ptr<engine::FootStepSoundSetup> ground_step_sounds;
    std::shared_ptr<engine::FootStepSoundSetup> step_sounds;
    engine::IntrusivePointer<engine::SoundPlayHandle> bounce_sound;

    PlayerWalkView();
    ~PlayerWalkView() override;

    bool follow_platform();
    void head_offset(engine::Vector3<float>& head, float& pitch_offset, float& roll_offset) const;
    void apply_head_matrix();
    void load_foot_step_sounds(engine::JobState& job);
    void update_camera();
    void look(engine::Vector3<float> const& new_position, engine::Vector3<float> const& direction) override;
    void reset_pitch() override;
    void rotate(float yaw_delta, float pitch_delta) override;
    void camera(engine::Matrix4x3rm<float>& camera_matrix, bool& valid, engine::Vector3<float>& camera_position) const override;
    std::int32_t next_step_sound_index();
    std::int32_t sound_environment_level() const;
    void accelerate_toward(float time_step, engine::Vector3<float> const& direction, float speed, bool head_mounted_display, float acceleration);
    void apply_friction(WalkStepContext const& context);
    void play_step_sound();
    void play_step_event(std::int32_t kind, WalkSurface const* surface);
    void trigger_step_sound(std::int32_t step_kind, std::int32_t ground_state, WalkSurface const* surface);
    void update_step_sounds(WalkStepContext const& context, std::int32_t previous_ground_state);
    void advance_steps(WalkStepContext const& context);
    void play_platform_step_sound();
    void play_landing(WalkStepContext const& context);
    void change_platform(std::int32_t unused_argument, std::uint32_t platform, WalkSurface const* surface);
    void probe_ground(WalkStepContext& context);
    void move_flying(WalkStepContext& context);
    void move_along_ground(WalkStepContext& context);
    void move_jumping(WalkStepContext& context);
    void move_in_air(WalkStepContext& context);
    void move_colliding(WalkStepContext const& context, bool with_gravity);
    bool slide_move(WalkStepContext const& context, bool with_gravity);
    void sweep_box(WalkSweepHit& hit, engine::Vector3<float> const& start, engine::Vector3<float> const& end) const;
    engine::Vector3<float> wish_displacement(float time_step, WalkStepContext const& context, bool include_vertical) const;
    void update_platform_heading(engine::Matrix4x3rm<float> const& world, engine::Matrix4x3rm<float> const& inverse_world);
    void update(float time_step, std::int32_t sub_step_index, std::int32_t sub_step_count, bool ignore_input) override;
    void step(float time_step, std::int32_t index);
    void settle_landing_recovery(float time_step);
    float input_speed() const;
    void project_off_ground(engine::Vector3<float> const& normal);
    void configure_collision_box();

private:
    static float walk_pitch_limited(PlayerWalkMode mode, float pitch);
    static engine::GameObject* platform_object(engine::IntrusivePointer<engine::RefObject> const& reference);
    static void ensure_inverse_world(engine::GameObject* object);
    static double platform_frame_duration();
    static bool moved_last_frame(engine::GameObject const* object);
};
}
