#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/various_types.hpp"
#include "nolimits/view_origin.hpp"

#include <cstdint>

namespace nolimits {
struct PlayViewController {
    PlayView* current_view = nullptr;
    PlayView* next_view = nullptr;
    engine::Matrix4x3rm<float> view_matrix = engine::Matrix4x3rm<float>::identity();
    engine::Vector3<float> view_position{};
    engine::Matrix4x3rm<float> camera_matrix = engine::Matrix4x3rm<float>::identity();
    engine::Vector3<float> camera_position{};
    engine::Matrix4x3rm<float> transition_matrix = engine::Matrix4x3rm<float>::identity();
    engine::Vector3<float> transition_position{};
    float transition_progress = 0;
    PlayViewType current_type = PlayViewType::none;
    PlayViewType next_type = PlayViewType::none;
    bool ride_view = false;
    bool ride_camera = false;
    bool view_valid = true;
    bool camera_valid = true;
    bool transition_valid = true;
    bool transition_from_ride_camera = false;
    bool switch_pending = false;
    bool transition_pending = false;
    PlayViewTransition transition = PlayViewTransition::none;

    void set_view(PlayView* view, PlayViewType type, std::int32_t transition_request, ViewOrigin const* origin);
    void apply_next_view();
    void update(float time_step, std::int32_t sub_step_index, std::int32_t sub_step_count, bool ignore_input);
    bool can_switch_to(PlayViewType type) const;
    bool attaches_to_ride() const;
    bool has_zoom() const;
    float field_of_view() const;
    float zoom() const;
    bool position_and_angles(engine::Vector3<float>& position, float& pitch, float& yaw) const;
    void compute_camera();
    void set_target(engine::Vector3<float> const& target);
    bool attach(void const* ride_object);
    bool move(float time_step, bool enabled);
    void rotate(float yaw_delta, float pitch_delta);
    void place_camera(engine::Vector3<float> const* position, engine::Vector3<float> const* direction, engine::Vector3<float> const* up);
};
}
