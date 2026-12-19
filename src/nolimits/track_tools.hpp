#pragma once

#include "engine/matrix.hpp"
#include "nolimits/step_coord.hpp"
#include "engine/vector.hpp"

#include <cstdint>

namespace nolimits {


struct ElementTrackData;

struct RollAngle {
    double angle = 0;
    bool vertical = false;

    void transform(ElementTrackData const* data, engine::Matrix4x3rm<double> const* frame, double distance);
};

engine::Vector3<double> up_direction(engine::Matrix4x3rm<double> const& frame);

engine::Vector3<double> travel_direction(engine::Matrix4x3rm<double> const& frame);

void build_inverse_look_at_frame(engine::Vector3<double> const& eye, engine::Vector3<double> const& direction, engine::Vector3<double> const& up,
                                 engine::Matrix4x3rm<double>& frame);

void horizontal_frame_from_direction(engine::Vector3<double> const& direction, engine::Matrix4x3rm<double>& frame, double roll);

void vertical_frame_from_direction(engine::Vector3<double> const& direction, engine::Matrix4x3rm<double>& frame, double roll);

void frame_from_direction(bool vertical, engine::Vector3<double> const& direction, engine::Matrix4x3rm<double>& frame, double roll);

double horizontal_roll_angle(engine::Matrix4x3rm<double> const& frame);

double vertical_roll_angle(engine::Matrix4x3rm<double> const& frame);

enum class VerticalTolerance {
    degrees_45,
    degrees_15,
    degrees_75,
};

RollAngle roll_angle(engine::Matrix4x3rm<double> const& frame, VerticalTolerance vertical_tolerance);

void skew_around_y(engine::Matrix4x3rm<float>& matrix, float angle);

}
