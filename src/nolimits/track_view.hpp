#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/track_position.hpp"

namespace nolimits {
struct TrackView : PlayView {
    NLTrackPos track_position;
    engine::Matrix4x3rm<float> matrix;
    float pitch = 0;
    float yaw = 0;
    bool step_input_held = false;

    TrackView();
    bool move(float time_step, bool enabled) override;
    void set_matrix(engine::Matrix4x3rm<float> const& new_matrix);
    void reset_pitch() override;
    void camera(engine::Matrix4x3rm<float>& camera_matrix, bool& valid, engine::Vector3<float>& camera_position) const override;
    void rotate(float yaw_delta, float pitch_delta) override;
};
}
