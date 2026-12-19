#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/ride_view.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>

namespace nolimits {
struct PursuitView : RideView {
    engine::Vector3<float> offset;

    PursuitView();

    void rotate(float yaw_delta, float pitch_delta) override;
    void camera(engine::Matrix4x3rm<float>& matrix, bool& valid, engine::Vector3<float>& camera_position) const override;
    void update(float time_step, std::int32_t sub_step_index, std::int32_t sub_step_count, bool ignore_input) override;
};
}
