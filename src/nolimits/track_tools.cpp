#include "nolimits/track_tools.hpp"

#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "nolimits/track.hpp"

#include <cmath>
#include <numbers>

namespace nolimits {
namespace {
constexpr auto DIRECTION_BOUND = 0x1p-22;
constexpr auto VERTICAL_COMPONENT_BOUND = 0.1;
constexpr engine::Vector3<double> UNIT_UP = {.x = 0, .y = 1, .z = 0};

template <typename UpReader>
double signed_roll_against(engine::Matrix4x3rm<double> const& frame, engine::Matrix4x3rm<double> reference, UpReader read_up) {
    auto const up = read_up(frame);
    auto const angle = engine::angle_between(up, read_up(reference), true);
    auto negative = reference;
    reference.rotate_locally_around_z(angle);
    negative.rotate_locally_around_z(-angle);
    return engine::dot(read_up(negative), up) > engine::dot(read_up(reference), up) ? -angle : angle;
}
}

engine::Vector3<double> up_direction(engine::Matrix4x3rm<double> const& frame) {
    return {.x = frame.rows[0][1], .y = frame.rows[1][1], .z = frame.rows[2][1]};
}

engine::Vector3<double> travel_direction(engine::Matrix4x3rm<double> const& frame) {
    return {.x = -frame.rows[0][2], .y = -frame.rows[1][2], .z = -frame.rows[2][2]};
}

void horizontal_frame_from_direction(engine::Vector3<double> const& direction, engine::Matrix4x3rm<double>& frame, double roll) {
    auto const pitch = std::atan2(direction.y, std::sqrt(direction.x * direction.x + direction.z * direction.z));
    auto yaw = 0.0;
    if (!(std::fabs(direction.x) < DIRECTION_BOUND && std::fabs(direction.z) < DIRECTION_BOUND)) {
        yaw = std::atan2(-direction.x, -direction.z);
    }
    frame = engine::Matrix4x3rm<double>::identity();
    if (yaw != 0) {
        frame.rotate_locally_around_y(yaw);
    }
    if (pitch != 0) {
        frame.rotate_locally_around_x(pitch);
    }
    if (roll != 0) {
        frame.rotate_locally_around_z(roll);
    }
}

void vertical_frame_from_direction(engine::Vector3<double> const& direction, engine::Matrix4x3rm<double>& frame, double roll) {
    auto const pitch = std::atan2(direction.z, std::sqrt(direction.x * direction.x + direction.y * direction.y));
    auto yaw = 0.0;
    if (!(std::fabs(direction.x) < DIRECTION_BOUND && std::fabs(direction.y) < DIRECTION_BOUND)) {
        yaw = std::atan2(-direction.x, direction.y);
    }
    frame.set_rotation_around_x(std::numbers::pi / 2);
    if (yaw != 0) {
        frame.rotate_locally_around_y(yaw);
    }
    frame.rotate_locally_around_x(pitch);
    if (roll != 0) {
        frame.rotate_locally_around_z(roll);
    }
}

void frame_from_direction(bool vertical, engine::Vector3<double> const& direction, engine::Matrix4x3rm<double>& frame, double roll) {
    if (vertical) {
        vertical_frame_from_direction(direction, frame, roll);
        return;
    }
    horizontal_frame_from_direction(direction, frame, roll);
}

double horizontal_roll_angle(engine::Matrix4x3rm<double> const& frame) {
    if (std::fabs(frame.rows[0][2]) > VERTICAL_COMPONENT_BOUND || std::fabs(frame.rows[2][2]) > VERTICAL_COMPONENT_BOUND) {
        return std::atan2(frame.rows[1][0], frame.rows[1][1]);
    }
    engine::Matrix4x3rm<double> reference;
    horizontal_frame_from_direction(travel_direction(frame), reference, 0);
    return signed_roll_against(frame, reference, up_direction);
}

double vertical_roll_angle(engine::Matrix4x3rm<double> const& frame) {
    engine::Matrix4x3rm<double> reference;
    vertical_frame_from_direction(travel_direction(frame), reference, 0);
    return signed_roll_against(frame, reference, [](engine::Matrix4x3rm<double> const& oriented) { return oriented.rotate_vector(UNIT_UP); });
}

RollAngle roll_angle(engine::Matrix4x3rm<double> const& frame, VerticalTolerance vertical_tolerance) {
    auto threshold = vertical_tolerance == VerticalTolerance::degrees_15 ? 0x1.ee8dd4748bf15p-1 : 0x1.6a09e667f3bcdp-1;
    if (vertical_tolerance == VerticalTolerance::degrees_75) {
        threshold = 0x1.0907dc1930690p-2;
    }
    if (std::fabs(frame.rows[1][2]) > threshold) {
        return {.angle = vertical_roll_angle(frame), .vertical = true};
    }
    return {.angle = horizontal_roll_angle(frame), .vertical = false};
}

void skew_around_y(engine::Matrix4x3rm<float>& matrix, float angle) {
    ASSERT(std::fabs(angle) < std::numbers::pi_v<float> / 2);
    matrix.rotate_locally_around_y(angle);
    auto skew = engine::Matrix4x3rm<float>::identity();
    skew.rows[0][2] = -std::tan(angle);
    matrix *= skew;
    auto const inverse_cosine = 1 / std::cos(angle);
    for (auto& row : matrix.rows) {
        row[0] = inverse_cosine * row[0];
    }
}

void build_inverse_look_at_frame(engine::Vector3<double> const& eye, engine::Vector3<double> const& direction, engine::Vector3<double> const& up,
                                 engine::Matrix4x3rm<double>& frame) {
    frame.set_look_at(eye.x, eye.y, eye.z, eye.x + direction.x, eye.y + direction.y, eye.z + direction.z, up.x, up.y, up.z);
    frame.invert_rigid();
}

}
