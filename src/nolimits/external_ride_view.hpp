#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/external_ride_camera.hpp"
#include "nolimits/play_view.hpp"

namespace nolimits {
struct NLExternalRideView : PlayView {
    engine::IntrusivePointer<ExternalRideCamera> camera_object;
    float pitch = 0;
    float yaw = 0;

    NLExternalRideView();
    ~NLExternalRideView() override;
    void release_camera();
    void set_camera(ExternalRideCamera* camera);

    void reset_pitch() override;
    void rotate(float yaw_delta, float pitch_delta) override;
    bool has_camera() const override;
    bool has_pending_view_transition() const;
    void camera(engine::Matrix4x3rm<float>& matrix, bool& valid, engine::Vector3<float>& camera_position) const override;
    void activate(bool from_walk_view) override;
    void deactivate() override;
    bool exit_placement(ViewExitPlacement* placement) const override;
};
}
