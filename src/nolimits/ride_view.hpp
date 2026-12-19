#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/play_view.hpp"

namespace nolimits {
struct RideView : PlayView {
    void const* ride_object = nullptr;
    engine::Matrix4x3rm<float> view_matrix;
    engine::Matrix4x3rm<float> eye_matrix;
    engine::Matrix4x3rm<float> car_matrix;
    float pitch = 0;
    float yaw = 0;
    bool camera_valid = false;
    bool listener_valid = false;

    RideView();

    void reset();
    void reset_pitch() override;
    void activate(bool from_walk_view) override;
    void deactivate() override;
    void rotate(float yaw_delta, float pitch_delta) override;
    bool has_camera() const override;
    void camera(engine::Matrix4x3rm<float>& matrix, bool& valid, engine::Vector3<float>& camera_position) const override;
    bool attach(void const* attached_object) override;
    bool exit_placement(ViewExitPlacement* placement) const override;
};
}
