#include "nolimits/a_steering_gear.hpp"

#include "engine/game_object.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/moving_object.hpp"
#include "engine/quaternion.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "engine/vector.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/roll_thing_objects.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
ASteeringGear* ASteeringGear::steering_gear() const {
    return const_cast<ASteeringGear*>(this);
}

void ASteeringGear::place_knuckle_frame(engine::Matrix4x3rm<float>& knuckle_frame, engine::Matrix4x3rm<float> const& source, float offset, float angle) {
    knuckle_frame = source;
    knuckle_frame.translate_locally(offset, 0, 0);
    knuckle_frame.rotate_locally_around_y(angle);
    knuckle_frame.translate_locally(-offset, 0, 0);
}

bool ASteeringGear::solve_steering_linkage(double& angle, double track_width, double arm_angle, double arm_length, double steering_angle) {
    angle = 0.0;
    auto const negative_length = -arm_length;
    auto const rotated_angle = steering_angle - arm_angle;
    auto const arm_x = std::sin(rotated_angle) * negative_length;
    auto const arm_z = std::cos(rotated_angle) * arm_length;
    auto const arm_z_squared = arm_z * arm_z;
    auto const offset_x = arm_x - track_width;
    auto const reach_squared = offset_x * offset_x + arm_z_squared;
    if (std::fabs(reach_squared) < 0x1p-22) {
        return false;
    }
    auto const length_squared = arm_length * arm_length;
    auto const width_squared = track_width * track_width;
    auto const doubled_negative_length = arm_length * -2.0;
    auto const arm_sine = std::sin(arm_angle);
    auto const first_factor = doubled_negative_length * arm_sine + track_width;
    auto const second_factor = -doubled_negative_length * arm_sine - track_width;
    auto const product = first_factor * second_factor;
    auto const coupling = length_squared * 2.0 + product - width_squared;
    auto const twice_arm_z_squared = arm_z_squared + arm_z_squared;
    auto const linear = (twice_arm_z_squared * track_width + coupling * offset_x) / reach_squared;
    auto const constant = (coupling * coupling + (length_squared - width_squared) * (arm_z_squared * -4.0)) / (reach_squared * -4.0);
    auto const half = linear * -0.5;
    auto const discriminant = half * half + constant;
    if (discriminant < 0.0) {
        return false;
    }
    auto const root = std::sqrt(discriminant);
    auto const first_x = root - half - track_width;
    auto const second_x = -half - root - track_width;
    auto const first_x_squared = first_x * first_x;
    auto const first_height_squared = length_squared - first_x_squared;
    auto const second_x_squared = second_x * second_x;
    auto const second_height_squared = length_squared - second_x_squared;
    auto const first_negative = first_height_squared < 0.0;
    auto const second_negative = second_height_squared < 0.0;
    auto const first_height = first_height_squared >= 0.0 ? std::sqrt(first_height_squared) : 0.0;
    auto second_height = 0.0;
    if (!second_negative) {
        second_height = std::sqrt(second_height_squared);
    } else if (first_negative) {
        return false;
    }
    auto const first_angle = std::atan2(-first_x, first_height) - arm_angle;
    auto const second_angle = std::atan2(-second_x, second_height) - arm_angle;
    if (first_negative || second_negative) {
        angle = first_height_squared >= 0.0 ? first_angle : second_angle;
        return true;
    }
    angle = second_angle < first_angle ? second_angle : first_angle;
    return true;
}

void ASteeringGear::apply_pose() {
    engine::convert(frame, render_frame);
    auto const carrier = carrier_car.lock();
    engine::Matrix4x3rm<float> carrier_frame;
    engine::convert(carrier->frame, carrier_frame);
    carrier_frame.translate_locally(0, 0, static_cast<float>(axle_offset));
    auto inverse_rotation = carrier_frame;
    inverse_rotation.transpose_rotation();
    axle_frame = carrier_frame;
    if (follows_bank) {
        engine::Vector3<float> const up = {.x = render_frame.rows[0][1], .y = render_frame.rows[1][1], .z = render_frame.rows[2][1]};
        auto const local_up = inverse_rotation.rotate_vector(up);
        axle_frame.rotate_locally_around_z(-std::atan2(local_up.x, local_up.y));
    }
    engine::Vector3<float> const back = {.x = -render_frame.rows[0][2], .y = -render_frame.rows[1][2], .z = -render_frame.rows[2][2]};
    auto const local_back = inverse_rotation.rotate_vector(back);
    auto const yaw = static_cast<double>(std::atan2(-local_back.x, -local_back.z));
    if (has_steering_linkage) {
        auto const limited = maximum_steering_angle > yaw ? yaw : maximum_steering_angle;
        auto const clamped = -maximum_steering_angle < yaw ? limited : -maximum_steering_angle;
        auto const arm_x = kingpin_offset - steering_arm_x;
        auto const arm_x_squared = arm_x * arm_x;
        auto const arm_z_squared = steering_arm_z * steering_arm_z;
        auto const arm_length = std::sqrt(arm_x_squared + arm_z_squared);
        auto const arm_angle = std::atan2(arm_x, std::fabs(steering_arm_z));
        auto inner_angle = 0.0;
        if (!solve_steering_linkage(inner_angle, kingpin_offset + kingpin_offset, arm_angle, arm_length, std::fabs(clamped))) {
            steering_angles[0] = clamped;
            steering_angles[1] = clamped;
        } else if (!(clamped < 0.0)) {
            steering_angles[0] = inner_angle;
            steering_angles[1] = clamped;
        } else {
            steering_angles[0] = clamped;
            steering_angles[1] = -inner_angle;
        }
    } else {
        steering_angles[0] = yaw;
        steering_angles[1] = yaw;
    }
    if (has_rear_bogie) {
        engine::Vector3<double> const left = {.x = -half_wheel_spacing, .y = 0, .z = 0};
        engine::Vector3<double> const right = {.x = half_wheel_spacing, .y = 0, .z = 0};
        auto const left_local = inverse_rotation.rotate_vector(engine::narrowed(bogie_frames[1].transform_point(left) - bogie_frames[0].transform_point(left)));
        steering_angles[2] = static_cast<double>(std::atan2(left_local.y, left_local.z));
        auto const right_local =
            inverse_rotation.rotate_vector(engine::narrowed(bogie_frames[1].transform_point(right) - bogie_frames[0].transform_point(right)));
        steering_angles[3] = static_cast<double>(std::atan2(right_local.y, right_local.z));
    } else {
        auto const tilt = static_cast<double>(std::atan2(local_back.y, -local_back.z));
        steering_angles[2] = tilt;
        steering_angles[3] = tilt;
    }
    auto const kingpin = static_cast<float>(kingpin_offset);
    if (swings_before_steering) {
        place_wheel_frame(swing_frames[0], axle_frame, wheel_pivot_height, -static_cast<float>(steering_angles[2]));
        place_wheel_frame(swing_frames[1], axle_frame, wheel_pivot_height, -static_cast<float>(steering_angles[3]));
        place_knuckle_frame(knuckle_frames[0], swing_frames[0], -kingpin, static_cast<float>(steering_angles[0]));
        place_knuckle_frame(knuckle_frames[1], swing_frames[1], kingpin, static_cast<float>(steering_angles[1]));
    } else {
        place_knuckle_frame(knuckle_frames[0], axle_frame, -kingpin, static_cast<float>(steering_angles[0]));
        place_knuckle_frame(knuckle_frames[1], axle_frame, kingpin, static_cast<float>(steering_angles[1]));
        place_wheel_frame(swing_frames[0], knuckle_frames[0], wheel_pivot_height, -static_cast<float>(steering_angles[2]));
        place_wheel_frame(swing_frames[1], knuckle_frames[1], wheel_pivot_height, -static_cast<float>(steering_angles[3]));
    }
    tie_rod_frame = axle_frame;
    if (has_steering_linkage) {
        auto const arm_x = kingpin_offset - steering_arm_x;
        auto const arm_angle = std::atan2(arm_x, steering_arm_z);
        auto const arm_x_squared = arm_x * arm_x;
        auto const arm_z_squared = steering_arm_z * steering_arm_z;
        auto const arm_length = std::sqrt(arm_x_squared + arm_z_squared);
        auto const left_angle = arm_angle + steering_angles[0];
        auto const left_x = static_cast<float>(arm_length * std::sin(left_angle) - kingpin_offset);
        auto const left_z = static_cast<float>(arm_length * std::cos(left_angle));
        auto const right_angle = steering_angles[1] - arm_angle;
        auto const right_x = static_cast<float>(arm_length * std::sin(right_angle) + kingpin_offset);
        auto const right_z = static_cast<float>(arm_length * std::cos(right_angle));
        auto const center_x = (left_x + right_x) * 0.5f;
        auto const center_z = (left_z + right_z) * 0.5f;
        tie_rod_frame.translate_locally(center_x, 0, center_z);
        tie_rod_frame.rotate_locally_around_y(std::atan2(-(right_z - center_z), right_x - center_x));
        tie_rod_frame.translate_locally(0, 0, -static_cast<float>(steering_arm_z));
    }
}

namespace {
constexpr double STEERING_ANGLE_STEP = 0.01;
}

ASteeringGear::ASteeringGear(std::int32_t index, bool new_has_steering_linkage, bool new_swings_before_steering, double new_half_bogie_spacing,
                                 engine::Vector3<double> const& new_coupler_offset, double track_width, double new_kingpin_offset,
                                 double new_wheel_pivot_height, double new_steering_arm_x, double new_steering_arm_z)
    : Gear(index, new_half_bogie_spacing, new_coupler_offset) {
    half_wheel_spacing = track_width * 0.5;
    kingpin_offset = new_kingpin_offset;
    axle_offset = 0;
    wheel_pivot_height = new_wheel_pivot_height;
    steering_arm_x = new_steering_arm_x;
    steering_arm_z = new_steering_arm_z;
    has_steering_linkage = new_has_steering_linkage;
    follows_bank = false;
    render_frame = engine::Matrix4x3rm<float>::identity();
    axle_frame = engine::Matrix4x3rm<float>::identity();
    knuckle_frames[0] = engine::Matrix4x3rm<float>::identity();
    knuckle_frames[1] = engine::Matrix4x3rm<float>::identity();
    swing_frames[0] = engine::Matrix4x3rm<float>::identity();
    swing_frames[1] = engine::Matrix4x3rm<float>::identity();
    tie_rod_frame = engine::Matrix4x3rm<float>::identity();
    steering_angles = {};
    swings_before_steering = new_swings_before_steering;
    auto last_angle = 0.0;
    if (!new_has_steering_linkage) {
        do {
            last_angle = last_angle + STEERING_ANGLE_STEP;
        } while (last_angle <= engine::radians(90.0));
        maximum_steering_angle = last_angle;
        return;
    }
    auto candidate = last_angle + STEERING_ANGLE_STEP;
    maximum_steering_angle = candidate;
    auto searching = true;
    for (;;) {
        if (searching) {
            auto const arm_offset = kingpin_offset - steering_arm_x;
            auto const arm_length = std::sqrt(arm_offset * arm_offset + steering_arm_z * steering_arm_z);
            auto const arm_angle = std::atan2(arm_offset, std::fabs(steering_arm_z));
            auto solved_angle = 0.0;
            if (!solve_steering_linkage(solved_angle, kingpin_offset + kingpin_offset, arm_angle, arm_length, std::fabs(candidate))) {
                maximum_steering_angle = last_angle;
                return;
            }
            last_angle = maximum_steering_angle;
            if (!(last_angle <= engine::radians(90.0))) {
                return;
            }
        } else {
            last_angle = candidate;
            if (!(last_angle <= engine::radians(90.0))) {
                return;
            }
        }
        searching = has_steering_linkage;
        candidate = last_angle + STEERING_ANGLE_STEP;
        maximum_steering_angle = candidate;
    }
}

void ASteeringGear::update_object_frames() {
    std::array<NamedFrameBinding, 6> bindings;
    bindings[0] = {.name = "GEARPVTL", .frame = &knuckle_frames[0]};
    bindings[1] = {.name = "GEARPVTR", .frame = &knuckle_frames[1]};
    bindings[2] = {.name = "GEARPCHL", .frame = &swing_frames[0]};
    bindings[3] = {.name = "GEARPCHR", .frame = &swing_frames[1]};
    std::size_t next = 4;
    if (has_steering_linkage) {
        bindings[next++] = {.name = "GEARASTBAR", .frame = &tie_rod_frame};
    }
    bindings[next++] = {.name = nullptr, .frame = &render_frame};
    apply_named_frames(static_cast<std::int32_t>(next), bindings.data());
}
}
