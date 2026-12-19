#include "nolimits/step_point.hpp"

#include "engine/intersection.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster.hpp"

#include <cmath>
#include <numbers>

namespace nolimits {
void StepPoint::to_matrix(engine::Matrix4x3rm<double>& matrix) const {
    orientation.to_matrix(matrix);
    matrix.rows[0][3] = position.x;
    matrix.rows[1][3] = position.y;
    matrix.rows[2][3] = position.z;
}

namespace {
constexpr auto SMALLEST_ROTATION = 0x1p-22;
}

void StepPoint::transport_orientation(StepPoint const& previous, engine::Vector3<double>& incoming, engine::Vector3<double> const& outgoing) {
    auto const axis = engine::fused_cross(incoming, outgoing);
    auto const sine = engine::length(axis);
    auto rotated = sine >= SMALLEST_ROTATION;
    auto angle = std::numbers::pi / 2;
    if (rotated && sine < 1) {
        angle = std::asin(sine);
        rotated = !(angle < SMALLEST_ROTATION);
    }
    if (!rotated) {
        orientation = previous.orientation;
        return;
    }
    auto const unit_axis = axis * (1.0 / sine);
    auto const half_angle = angle * 0.5;
    auto const half_sine = std::sin(half_angle);
    auto const half_cosine = std::cos(half_angle);
    engine::Quaternion<double> const rotation = {
        .x = unit_axis.x * half_sine, .y = unit_axis.y * half_sine, .z = unit_axis.z * half_sine, .w = half_cosine};
    orientation = rotation.product(previous.orientation);
    orientation.normalize();
    incoming = outgoing;
}

void StepPoint::initialize(engine::Vector3<double> const& at) {
    position = at;
    orientation = {};
    cumulative_arc_length = 0;
    four_dimensional_parameter = 0;
    sky_light_factor = 1;
    speed = 0;
    ride_time = -1;
}

engine::Vector3<double> StepPoint::position_at_offset(engine::Vector2<double> const& planar_offset) const {
    engine::Matrix4x3rm<double> frame;
    to_matrix(frame);
    return frame.transform_point_xy(planar_offset);
}
}
