#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/flags.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"
#include "engine/matrix4x4.hpp"
#include "nolimits/play_command.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/track_position.hpp"
#include "nolimits/registerable_entity_object.hpp"
#include "nolimits/view_origin.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace engine {
struct FootStepSoundSetup;
struct GameObject;
struct SoundPlayHandle;
struct VirtualRealityDevice;
struct JobState;
}

namespace nolimits {

struct Ride;

engine::Vector3<float>& view_movement_input();
inline bool fast_view_movement = false;
inline bool slow_view_movement = false;
inline bool stick_view_movement = false;
inline float target_view_distance = 0.0f;
inline bool target_view_distance_valid = false;

struct ViewExitPlacement {
    engine::Vector3<float> position;
    engine::Vector3<float> forward;
    engine::Vector3<float> up;
    bool position_valid = false;
    bool orientation_valid = false;
    bool harness_open = false;
};

struct PlayView {
    bool attaches_to_ride = false;
    bool has_zoom = false;

    virtual ~PlayView();
    virtual void rotate(float yaw_delta, float pitch_delta);
    virtual void look(engine::Vector3<float> const& position, engine::Vector3<float> const& direction);
    virtual bool move(float time_step, bool enabled);
    virtual void update(float time_step, std::int32_t sub_step_index, std::int32_t sub_step_count, bool ignore_input);
    virtual void reset_pitch();
    virtual bool has_camera() const;
    virtual void camera(engine::Matrix4x3rm<float>& matrix, bool& valid, engine::Vector3<float>& camera_position) const = 0;
    virtual bool position_and_angles(engine::Vector3<float>& position, float& pitch, float& yaw) const;
    virtual float zoom() const;
    virtual float field_of_view() const;
    virtual void set_target(engine::Vector3<float> const& target);
    virtual bool attach(void const* ride_object);
    virtual void activate(bool from_walk_view);
    virtual void deactivate();
    virtual bool exit_placement(ViewExitPlacement* placement) const;
};

struct NLCoaster;
struct BaseTrack;

struct ExternalRideCameraHint {
    PlayCommand command_identifier;
    std::string text;
};

enum class SurfaceFlag : std::uint32_t {
    slippery = 1u << 0,
    silent_landing = 1u << 1,
    silent_step = 1u << 2,
};

}

template <>
inline constexpr bool is_flag_enum<nolimits::SurfaceFlag> = true;

namespace nolimits {

struct WalkSurface {
    SurfaceFlag flags : 3 = {};
    std::uint32_t material : 8 = 0;
};

struct WalkSweepHit {
    engine::Plane<float> plane;
    engine::Vector3<float> position;
    float time = 0;
    WalkSurface surface;
    std::uint32_t entity = 0;
};

struct WalkStepContext {
    float time_step = 0;
    engine::Vector3<float> forward;
    engine::Vector3<float> right;
    engine::Vector3<float> up;
    engine::Vector3<float> position;
    engine::Vector3<float> velocity;
    WalkSweepHit ground_hit;
    std::int32_t ground_state = 0;
    engine::VirtualRealityDevice* head_mounted_display = nullptr;
    bool head_mounted_display_present = false;
    bool head_mounted_display_motion = false;
};

enum class PlayerWalkMode {
    walking,
    flying,
    restricted,
    locked,
};

enum class WalkState {
    jumping = 1u << 0,
    crouching = 1u << 1,
    landing_pending = 1u << 2,
    landed_hard = 1u << 3,
    mirrored_step = 1u << 4,
    grounded = 1u << 5,
    ground_contact = 1u << 6,
    probing_ground = 1u << 7,
    platform_attached = 1u << 8,
};

}

template <>
inline constexpr bool is_flag_enum<nolimits::WalkState> = true;

namespace nolimits {

enum class MoveSpeedClass {
    slow,
    normal,
    fast,
};

enum class PlayViewType {
    none,
    editor_fly,
    fly,
    fly_by,
    walk,
    ride,
    target,
    pursuit,
    track,
    external_ride,
};

enum class PlayViewCycleSlot {
    ride,
    fly_by,
    target_automatic_zoom,
    target_manual_zoom,
    pursuit,
};

enum class ViewCycleState {
    cycling,
    free_view,
    external_ride,
};

enum class PlayViewTransition {
    none,
    blend,
    hold,
    fade,
    fade_in,
};

}
