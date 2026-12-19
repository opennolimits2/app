#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>

namespace nolimits {
struct TargetView : PlayView {
    engine::Vector3<float> eye;
    engine::Vector3<float> target;
    engine::Matrix4x3rm<float> matrix;
    float field_of_view_radians = 0;
    float zoom_factor = 0;

    TargetView();

    void update_matrix();
    void camera(engine::Matrix4x3rm<float>& camera_matrix, bool& valid, engine::Vector3<float>& camera_position) const override;
    void update(float time_step, std::int32_t sub_step_index, std::int32_t sub_step_count, bool ignore_input) override;
    float zoom() const override;
    float field_of_view() const override;
    void set_target(engine::Vector3<float> const& new_target) override;
};
}
