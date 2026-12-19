#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/play_view.hpp"

namespace nolimits {
struct EditorFlyView : PlayView {
    float yaw = 0;
    float pitch = 0;
    engine::Vector3<float> position;

    EditorFlyView();
    void set(engine::Vector3<float> const& new_position, float new_pitch, float new_yaw);
    bool position_and_angles(engine::Vector3<float>& camera_position, float& camera_pitch, float& camera_yaw) const override;
    void camera(engine::Matrix4x3rm<float>& matrix, bool& valid, engine::Vector3<float>& camera_position) const override;
    void rotate(float yaw_delta, float pitch_delta) override;
    void look(engine::Vector3<float> const& new_position, engine::Vector3<float> const& direction) override;
    void reset_pitch() override;
    bool move(float time_step, bool enabled) override;
};
}
