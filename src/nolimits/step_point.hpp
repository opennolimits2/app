#pragma once

#include "engine/matrix.hpp"
#include "engine/quaternion.hpp"
#include "engine/vector.hpp"

namespace nolimits {
struct StepPoint {
    double cumulative_arc_length = 0;
    double four_dimensional_parameter = 0;
    double speed = 0;
    double ride_time = -1;
    engine::Vector3<double> position;
    engine::Quaternion<double> orientation;
    float sky_light_factor = 1;

    void to_matrix(engine::Matrix4x3rm<double>& matrix) const;
    void initialize(engine::Vector3<double> const& at);
    void transport_orientation(StepPoint const& previous, engine::Vector3<double>& incoming, engine::Vector3<double> const& outgoing);
    engine::Vector3<double> position_at_offset(engine::Vector2<double> const& planar_offset) const;
};
}
