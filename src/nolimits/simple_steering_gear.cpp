#include "nolimits/simple_steering_gear.hpp"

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
#include <memory>

namespace nolimits {
void SimpleSteeringGear::apply_pose() {
    engine::convert(frame, render_frame);
    auto const carrier = carrier_car.lock();
    engine::Matrix4x3rm<float> carrier_frame;
    if (carrier != nullptr) {
        engine::convert(carrier->frame, carrier_frame);
    } else {
        carrier_frame = render_frame;
    }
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
    auto const yaw = std::atan2(-local_back.x, -local_back.z);
    axle_frame.rotate_locally_around_y(yaw);
    if (has_linked_frame) {
        auto const linked = linked_car.lock();
        if (linked != nullptr) {
            engine::convert(linked->frame, linked_frame);
            linked_frame.translate_locally(0, 0, static_cast<float>(linked_offset));
            linked_frame.rotate_locally_around_y(yaw);
        } else {
            linked_frame = axle_frame;
        }
    }
    if (has_rear_bogie) {
        engine::Vector3<double> const left = {.x = -half_wheel_spacing, .y = 0, .z = 0};
        engine::Vector3<double> const right = {.x = half_wheel_spacing, .y = 0, .z = 0};
        auto const left_direction = engine::narrowed(bogie_frames[0].transform_point(left) - bogie_frames[1].transform_point(left));
        auto const left_local = inverse_rotation.rotate_vector(left_direction);
        place_wheel_frame(wheel_frames[0], axle_frame, wheel_pivot_height, std::atan2(left_local.y, -left_local.z));
        auto const right_direction = engine::narrowed(bogie_frames[0].transform_point(right) - bogie_frames[1].transform_point(right));
        auto const right_local = inverse_rotation.rotate_vector(right_direction);
        place_wheel_frame(wheel_frames[1], axle_frame, wheel_pivot_height, std::atan2(right_local.y, -right_local.z));
    } else {
        auto const angle = std::atan2(local_back.y, -local_back.z);
        place_wheel_frame(wheel_frames[0], axle_frame, wheel_pivot_height, angle);
        place_wheel_frame(wheel_frames[1], axle_frame, wheel_pivot_height, angle);
    }
}

SimpleSteeringGear::SimpleSteeringGear(std::int32_t index, double new_half_bogie_spacing, engine::Vector3<double> const& new_coupler_offset,
                                           double track_width, double new_wheel_pivot_height)
    : Gear(index, new_half_bogie_spacing, new_coupler_offset) {
    half_wheel_spacing = track_width * 0.5;
    axle_frame = engine::Matrix4x3rm<float>::identity();
    linked_frame = engine::Matrix4x3rm<float>::identity();
    wheel_frames[0] = engine::Matrix4x3rm<float>::identity();
    wheel_frames[1] = engine::Matrix4x3rm<float>::identity();
    wheel_pivot_height = new_wheel_pivot_height;
    axle_offset = 0;
    linked_offset = 0;
    follows_bank = false;
    has_linked_frame = true;
}

void SimpleSteeringGear::set_linked_car(std::weak_ptr<Car> const& car, double new_linked_offset) {
    linked_car = car;
    linked_offset = new_linked_offset;
}

void SimpleSteeringGear::update_object_frames() {
    std::array<NamedFrameBinding, 5> bindings;
    std::size_t next = 0;
    if (has_linked_frame) {
        bindings[next++] = {.name = "GEARYAWC", .frame = &linked_frame};
    }
    bindings[next++] = {.name = "GEARPVTC", .frame = &axle_frame};
    bindings[next++] = {.name = "GEARPCHL", .frame = &wheel_frames[0]};
    bindings[next++] = {.name = "GEARPCHR", .frame = &wheel_frames[1]};
    bindings[next++] = {.name = nullptr, .frame = &render_frame};
    apply_named_frames(static_cast<std::int32_t>(next), bindings.data());
}
}
