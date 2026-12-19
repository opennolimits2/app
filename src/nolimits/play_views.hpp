#pragma once

#include "engine/application_callback_handler.hpp"
#include "engine/stereo_view_setup.hpp"
#include "engine/vector.hpp"
#include "nolimits/external_ride_camera.hpp"
#include "nolimits/external_ride_view.hpp"
#include "nolimits/fly_by_view.hpp"
#include "nolimits/play_perspective_common_view.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/play_view_controller.hpp"
#include "nolimits/player_walk_view.hpp"
#include "nolimits/pursuit_view.hpp"
#include "nolimits/ride_view.hpp"
#include "nolimits/target_view.hpp"

#include <cstdint>

namespace nolimits {
struct PlayViews {
    PlayViewController own_view_controller;
    PlayPerspectiveCommonView perspective_view;
    PlayerWalkView walk_view;
    RideView ride_view;
    FlyByView fly_by_view;
    PursuitView pursuit_view;
    TargetView target_view;
    NLExternalRideView external_ride_view;
    engine::Vector3<float> camera_velocity{};
    engine::Vector3<float> previous_camera_position{};
    engine::StereoViewSetup camera_setup;
    bool camera_tracked = false;
    bool ignore_input = false;

    bool is_walk_view() const;
    bool is_fly_view() const;
    bool is_ride_view() const;
    bool is_fly_by_view() const;
    bool is_pursuit_view() const;
    bool is_target_view() const;
    bool is_external_ride_view() const;
    float walk_view_yaw() const;
    void set_walk_view_yaw(float yaw);
    engine::Vector3<float> walk_view_position() const;
    void set_walk_view_position(engine::Vector3<float> const& position);
    void on_view_type_changed(PlayViewType previous_type, PlayViewType new_type);
    void reset_view_pitches();
    void switch_to_fly_view(void const* origin, std::int32_t transition_request);
    void rotate(float yaw_delta, float pitch_delta);
    void update_step(std::int32_t index, std::int32_t count, bool paused, float real_step_duration, float frame_duration);
    ViewCycleState cycle_state(PlayViewType* kind, PlayViewCycleSlot* index) const;
    void switch_to_walk_view(void const* origin, std::int32_t transition_request);
    void switch_to_ride_view(std::int32_t transition_request);
    void switch_to_free_view(void const* origin, std::int32_t transition_request);
    void switch_to_external_camera(ExternalRideCamera* camera, std::int32_t transition_request);
    void switch_to_fly_by_view(std::int32_t transition_request);
    void switch_to_pursuit_view(std::int32_t transition_request);
    void switch_to_target_view(std::int32_t transition_request);
    void set_target_view_automatic_zoom(bool enabled);
    bool has_view_transition_pending() const;
    void apply_view_transition();
    void place_camera(engine::Vector3<float> const* position, engine::Vector3<float> const* direction, engine::Vector3<float> const* up);
    void apply_start_view_mode(bool tight_ground_margin);
    PlayViews();
    PlayViews(PlayViews const&) = delete;
    PlayViews& operator=(PlayViews const&) = delete;
    ~PlayViews();
    void reset();
    void release();
    void start_free_view(PlayViewType type, ViewOrigin const* origin);
    void switch_to_ride_attached_view(PlayView* view, PlayViewType type, std::int32_t transition_request);
    bool can_enter_ride_view();

private:
    void start_walking(ViewOrigin const* origin);
};
}
