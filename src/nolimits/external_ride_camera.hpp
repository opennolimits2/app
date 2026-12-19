#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/registerable_entity_object.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
struct ExternalRideCamera : RegisterableEntityObject {
    ExternalRideCamera();
    ~ExternalRideCamera() override;
    void const* query_interface(void const* identifier) const override;

    std::string label;
    engine::Vector3<float> enter_warp_position;
    float enter_warp_radius = 0;
    engine::Vector3<float> exit_view_position;
    engine::Vector3<float> exit_view_look_direction = {.x = 0, .y = 0, .z = -1.0f};
    std::int32_t ride_index = -1;
    std::int32_t train_index = 0;
    std::int32_t car_index = 0;
    std::int32_t seat_index = 0;
    bool view_active = false;
    bool view_transition_pending = false;
    bool morphing_enabled = true;
    bool enter_warp_point_enabled = true;
    bool enter_warp_point_auto_activate = false;
    bool ride_attached = false;
    bool exit_view_enabled = false;
    bool exit_view_absolute = false;
    bool walk_mode = false;
    bool active = false;
    bool clamp_angles_enabled = true;
    engine::Matrix4x3rm<float> matrix = engine::Matrix4x3rm<float>::identity();
    std::vector<ExternalRideCameraHint> hints;

    void set_matrix(engine::Matrix4x4<float> const& source);
    void set_button_help(PlayCommand command, std::string const& text);
};
}
