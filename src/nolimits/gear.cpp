#include "nolimits/gear.hpp"

#include "engine/game_object.hpp"
#include "engine/graph_tools.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/moving_object.hpp"
#include "engine/node.hpp"
#include "engine/quaternion.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/spline.hpp"
#include "engine/texture.hpp"
#include "engine/vector.hpp"
#include "nolimits/a_steering_gear.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/roll_thing_objects.hpp"
#include "nolimits/train.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
engine::Matrix4x3rm<double> const* Gear::current_frame() const {
    return &frame;
}

ASteeringGear* Gear::steering_gear() const {
    return nullptr;
}

Gear* Gear::balancing_gear() const {
    return const_cast<Gear*>(this);
}

void Gear::set_on_track(bool all_bogies_on_track) {
    on_track = all_bogies_on_track;
    if (all_bogies_on_track) {
        return;
    }
    auto const rear_bogie = has_rear_bogie;
    bogie_positions[0].track = {};
    bogie_ranges[0].clear();
    if (!rear_bogie) {
        return;
    }
    bogie_positions[1].track = {};
    bogie_ranges[1].clear();
}

void Gear::set_bogie_frames(std::array<engine::Matrix4x3rm<double>, 2> const& frames) {
    auto const bogie_count = static_cast<std::size_t>(has_rear_bogie) + 1;
    for (std::size_t bogie = 0; bogie < bogie_count; ++bogie) {
        if (frames[bogie].differs_bitwise(bogie_frames[bogie])) {
            std::copy(frames.begin() + bogie, frames.begin() + bogie_count, bogie_frames.begin() + bogie);
            mark_changed(RollThingChange::placement);
            break;
        }
    }
    if (!has_changed(RollThingChange::placement)) {
        return;
    }
    if (has_rear_bogie) {
        engine::GraphTools::slerp_frames(frame, bogie_frames[0], bogie_frames[1], 0.5);
    } else {
        frame = bogie_frames[0];
    }
    coupling_point = frame.transform_point(coupler_offset);
    pivot_point = frame.transform_point({.x = coupler_offset.x, .y = coupler_offset.y, .z = 0});
}

void Gear::set_bogie_four_dimensional_parameters(std::array<double, 2> const& parameters) {
    four_dimensional_parameter_valid = true;
    if (parameters[0] != bogie_four_dimensional_parameters[0]) {
        bogie_four_dimensional_parameters[0] = parameters[0];
        mark_changed(RollThingChange::placement);
    }
    if (has_rear_bogie && parameters[1] != bogie_four_dimensional_parameters[1]) {
        bogie_four_dimensional_parameters[1] = parameters[1];
        mark_changed(RollThingChange::placement);
    }
    if (has_rear_bogie) {
        four_dimensional_parameter = bogie_four_dimensional_parameters[0] * 0.5 + bogie_four_dimensional_parameters[1] * 0.5;
        return;
    }
    four_dimensional_parameter = bogie_four_dimensional_parameters[0];
}

void Gear::place_wheel_frame(engine::Matrix4x3rm<float>& wheel_frame, engine::Matrix4x3rm<float> const& axle_frame, double wheel_pivot_height, float angle) {
    wheel_frame = axle_frame;
    wheel_frame.translate_locally(0, static_cast<float>(wheel_pivot_height), 0);
    wheel_frame.rotate_locally_around_x(angle);
    wheel_frame.translate_locally(0, -static_cast<float>(wheel_pivot_height), 0);
}

Gear::Gear(std::int32_t index, double new_half_bogie_spacing, engine::Vector3<double> const& new_coupler_offset)
    : RollThing(index) {
    is_bogie = true;
    coupler_offset = new_coupler_offset;
    half_bogie_spacing = std::fabs(new_half_bogie_spacing);
    train_offset = 0;
    train_point_offset = 0;
    coupling_point = {};
    pivot_point = {};
    bogie_frames[0] = engine::Matrix4x3rm<double>::identity();
    bogie_frames[1] = engine::Matrix4x3rm<double>::identity();
    frame = engine::Matrix4x3rm<double>::identity();
    four_dimensional_parameter = 0;
    bogie_four_dimensional_parameters = {};
    four_dimensional_parameter_valid = false;
    coupled_at_pivot = false;
    has_rear_bogie = new_half_bogie_spacing < 0 || new_half_bogie_spacing > 0;
}

Gear::~Gear() = default;

void Gear::apply_render_frame() {
    engine::Matrix4x3rm<float> render_frame;
    engine::convert<float, double>(frame, render_frame);
    NamedFrameBinding const binding{.name = nullptr, .frame = &render_frame};
    apply_named_frames(1, &binding);
}

engine::Vector3<float> Gear::bogie_position() const {
    return {
        .x = static_cast<float>(frame.rows[0][3]),
        .y = static_cast<float>(frame.rows[1][3]),
        .z = static_cast<float>(frame.rows[2][3]),
    };
}
}
