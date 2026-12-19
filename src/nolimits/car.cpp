#include "nolimits/car.hpp"

#include "engine/angle.hpp"
#include "engine/game_object.hpp"
#include "engine/graph_tools.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/moving_object.hpp"
#include "engine/noise.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/quaternion.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "engine/vector.hpp"
#include "nolimits/a_steering_gear.hpp"
#include "nolimits/arrow_4d_coaster_style.hpp"
#include "nolimits/back_balanced_car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/front_balanced_car.hpp"
#include "nolimits/gerstlauer_spinning_car.hpp"
#include "nolimits/mack_xtreme_spinner_spinning_car.hpp"
#include "nolimits/maurer_spinning_car.hpp"
#include "nolimits/train.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
using SpeedAverager = Averager<double, 16>;

engine::Matrix4x3rm<double> const* Car::current_frame() const {
    return &frame;
}

void Car::update_after_frames() {
}

void Car::randomize_passengers() {
}

void Car::set_swing_unlocked(bool) {
}

void Car::set_spin_unlocked(bool) {
}

void Car::update_object_frames() {
    auto const& objects = rendered_objects;
    if (objects.empty()) {
        return;
    }
    engine::Matrix4x3rm<float> car_frame;
    engine::convert(frame, car_frame);
    for (auto const& rendered : objects) {
        auto* object = rendered.object.get();
        auto const& current = static_cast<engine::MovingObject const*>(object)->local_frame;
        if (rendered.local_frame.is_identity()) {
            if (!(car_frame != current)) {
                continue;
            }
            static_cast<engine::MovingObject*>(object)->set_local_frame(&car_frame);
        } else {
            auto combined = car_frame;
            combined *= rendered.local_frame;
            if (!(combined != current)) {
                continue;
            }
            static_cast<engine::MovingObject*>(object)->set_local_frame(&combined);
        }
        mark_changed(RollThingChange::objects_changed);
    }
}

template <typename Base>
void VekomaMK1102Car<Base>::update_frame() {
    Base::update_frame();
    auto const& gear = *this->balancing_gear();
    if (!gear.on_track) {
        return;
    }
    if (gear.has_changed(RollThingChange::sky_light_changed)) {
        this->set_sky_light_factor((this->front_gear->sky_light_factor + this->rear_gear->sky_light_factor) * 0.5f);
    }
    if (!gear.has_changed(RollThingChange::placement)) {
        return;
    }
    four_dimensional_parameter = gear.four_dimensional_parameter;
}

template <typename Base>
void SwingingCar<Base>::update(float time_step) {
    if (swing_model.update(this->frame, time_step, !swing_unlocked, swing_unlocked)) {
        this->mark_changed(RollThingChange::pose);
    }
}

template <typename Base>
void SwingingCar<Base>::set_swing_unlocked(bool unlocked) {
    swing_unlocked = unlocked;
}

namespace {
engine::Vector3<double> seated_center_of_mass(bool randomized) {
    if (!randomized) {
        return {.x = 0, .y = 0, .z = 0.16};
    }
    auto const lateral_fraction = engine::random_fraction();
    auto const lateral = (1.0 - lateral_fraction) * -0.08 + lateral_fraction * 0.08;
    auto const longitudinal_fraction = engine::random_fraction();
    auto const longitudinal = (1.0 - longitudinal_fraction) * -0.16 + longitudinal_fraction * 0.16;
    return {.x = lateral, .y = 0, .z = longitudinal};
}

}

engine::Vector3<double> GerstlauerSpinningCar::passenger_center_of_mass(bool randomized) const {
    return seated_center_of_mass(randomized);
}

engine::Vector3<double> MaurerSpinningCar::passenger_center_of_mass(bool randomized) const {
    return seated_center_of_mass(randomized);
}

engine::Vector3<double> MackXtremeSpinnerSpinningCar::passenger_center_of_mass(bool randomized) const {
    return seated_center_of_mass(randomized);
}

template <typename Base>
void SwingingCar<Base>::reset(void* context) {
    RollThing::reset(context);
    swing_model.reset();
    swing_unlocked = false;
    this->mark_changed(RollThingChange::pose);
    if (this->front_gear == nullptr || this->train == nullptr) {
        return;
    }
    auto const& cars = this->train->cars;
    for (std::size_t index = 0; index != cars.size(); ++index) {
        if (cars[index].get() == this) {
            this->front_gear->lock_car_index = static_cast<std::int32_t>(index);
            return;
        }
    }
}

template <typename Base>
void SwingingCar<Base>::apply_pose() {
    engine::convert(this->frame, render_frame);
    engine::Matrix4x3rm<double> swung_frame;
    swing_model.apply(this->frame, swung_frame);
    engine::convert(swung_frame, swung_render_frame);
    auto const swing_angle = static_cast<float>(swing_model.angle);
    engine::Vector2<float> const mirrored_lower_pivot = {.x = -lower_pivot.x, .y = lower_pivot.y};
    auto const lower = lower_pivot;
    auto const upper = upper_pivot;
    auto const mirrored_upper_x = -upper.x;
    auto const link_height = lower.y - upper.y;
    auto const mirrored_rest_angle = std::atan2(upper.x - lower.x, link_height);
    auto const rest_angle = std::atan2(lower.x - upper.x, link_height);
    swing_model.apply(engine::Matrix4x3rm<double>::identity(), swung_frame);
    engine::Matrix4x3rm<float> swing;
    engine::convert(swung_frame, swing);
    auto const mirrored_swung = swing.transform_planar_point(mirrored_lower_pivot);
    auto const swung = swing.transform_planar_point(lower);
    auto const mirrored_swung_angle = std::atan2(upper.x + mirrored_swung.x, mirrored_swung.y - upper.y);
    auto const swung_angle = std::atan2(swung.x - upper.x, swung.y - upper.y);
    auto const mirrored_link_angle = -(mirrored_swung_angle - mirrored_rest_angle);
    auto const upper_negated_y = -upper.y;
    upper_link_frames[0] = render_frame;
    upper_link_frames[0].translate_locally_xy(mirrored_upper_x, upper.y);
    upper_link_frames[0].rotate_locally_around_z(mirrored_link_angle);
    upper_link_frames[0].translate_locally_xy(upper.x, upper_negated_y);
    auto const link_angle = -(swung_angle - rest_angle);
    upper_link_frames[1] = render_frame;
    upper_link_frames[1].translate_locally_xy(upper.x, upper.y);
    upper_link_frames[1].rotate_locally_around_z(link_angle);
    upper_link_frames[1].translate_locally_xy(mirrored_upper_x, upper_negated_y);
    lower_link_frames[0] = swung_render_frame;
    lower_link_frames[0].translate_locally_xy(mirrored_lower_pivot.x, mirrored_lower_pivot.y);
    lower_link_frames[0].rotate_locally_around_z(mirrored_link_angle - swing_angle);
    lower_link_frames[0].translate_locally_xy(-mirrored_lower_pivot.x, -mirrored_lower_pivot.y);
    lower_link_frames[1] = swung_render_frame;
    lower_link_frames[1].translate_locally_xy(lower.x, lower.y);
    lower_link_frames[1].rotate_locally_around_z(link_angle - swing_angle);
    lower_link_frames[1].translate_locally_xy(-lower.x, -lower.y);
}

template <typename Base>
void VekomaMK1102Car<Base>::apply_pose() {
    engine::convert(this->frame, render_frame);
    auto const angle = -engine::radians(four_dimensional_parameter);
    rotated_render_frame = render_frame;
    rotated_render_frame.rotate_locally_around_y(static_cast<float>(angle));
}

template <typename Base>
void VekomaMK1102Car<Base>::reset(void*) {
}

template <typename Base>
void Arrow4DCar<Base>::update_frame() {
    Base::update_frame();
    auto const& gear = *this->balancing_gear();
    if (!gear.on_track) {
        return;
    }
    if (gear.has_changed(RollThingChange::sky_light_changed)) {
        this->set_sky_light_factor((this->front_gear->sky_light_factor + this->rear_gear->sky_light_factor) * 0.5f);
    }
    if (!gear.has_changed(RollThingChange::placement)) {
        return;
    }
    four_dimensional_parameter = gear.four_dimensional_parameter;
    auto const center = gear.train->owner_coaster->four_dimensional_center;
    auto const front_offset = Arrow4DCoasterStyle::four_dimensional_offset(gear.bogie_four_dimensional_parameters[0], center);
    auto const rear_offset = Arrow4DCoasterStyle::four_dimensional_offset(gear.bogie_four_dimensional_parameters[1], center);
    pitch = std::atan2(front_offset - rear_offset, 0.864);
    auto const* steering_gear = gear.steering_gear();
    if (steering_gear == nullptr) {
        return;
    }
    steering_angles = steering_gear->steering_angles;
}

template <typename Base>
void Arrow4DCar<Base>::apply_pose() {
    engine::convert(this->frame, render_frame);
    auto const center = this->train->owner_coaster->four_dimensional_center;
    chassis_frame = render_frame;
    auto const offset = Arrow4DCoasterStyle::four_dimensional_offset(four_dimensional_parameter, center);
    chassis_frame.translate_locally(0, static_cast<float>(offset), 0);
    auto const steering_average = steering_angles[0] * 0.5 + steering_angles[1] * 0.5;
    arm_frames[0] = chassis_frame;
    arm_frames[0].translate_locally(0, 0.47f, 0);
    arm_frames[0].rotate_locally_around_x(static_cast<float>(pitch - steering_angles[2]));
    arm_frames[0].translate_locally(0, -0.47f, 0);
    arm_frames[1] = chassis_frame;
    arm_frames[1].translate_locally(0, 0.47f, 0);
    arm_frames[1].rotate_locally_around_x(static_cast<float>(pitch - steering_angles[3]));
    arm_frames[1].translate_locally(0, -0.47f, 0);
    auto const steering_angle = static_cast<float>(steering_average);
    wheel_frames[0] = arm_frames[0];
    wheel_frames[0].translate_locally(-1.12f, 0, 0.153f);
    wheel_frames[0].rotate_locally_around_y(steering_angle);
    wheel_frames[0].translate_locally(1.12f, 0, -0.153f);
    wheel_frames[1] = arm_frames[1];
    wheel_frames[1].translate_locally(1.12f, 0, 0.153f);
    wheel_frames[1].rotate_locally_around_y(steering_angle);
    wheel_frames[1].translate_locally(-1.12f, 0, -0.153f);
    speed_average.add(this->train->speed);
    auto const slowness = (30.0 - speed_average.average()) * 0.03333333333333333;
    auto const wobble = slowness > 0 ? std::fmin(slowness, 1.0) * 0.03 : 0.0;
    auto const four_dimensional_angle = -engine::radians(four_dimensional_parameter);
    auto const noise = engine::perlin_noise_3d(render_frame.rows[0][3] * 0.5f, render_frame.rows[1][3] * 0.5f, render_frame.rows[2][3] * 0.5f);
    auto const seat_angle = wobble * static_cast<double>(noise) + four_dimensional_angle;
    seat_frame = render_frame;
    seat_frame.translate_locally(0, 0.96f, 0);
    seat_frame.rotate_locally_around_x(static_cast<float>(seat_angle));
    seat_frame.translate_locally(0, -0.96f, 0);
}

template <typename Base>
void Arrow4DCar<Base>::reset(void*) {
    speed_average.clear();
}

template <typename Base>
void VekomaFlyerCar<Base>::update(float) {
    auto const position = this->train->flyer_position;
    if (position == flyer_position) {
        return;
    }
    flyer_position = position;
    this->mark_changed(RollThingChange::pose);
}

namespace {
constexpr float SMALLEST_CYLINDER_LENGTH = 0x1p-22f;

void rotate_part_about_pivot(engine::Vector3<float> const& rest_direction, engine::Vector3<float> const& direction, float angle,
                             engine::Vector3<float> const& pivot, engine::Matrix4x3rm<float>& frame) {
    if (!(angle >= SMALLEST_CYLINDER_LENGTH)) {
        return;
    }
    engine::Vector3<float> axis;
    engine::cross_dispatched(rest_direction, direction, axis);
    auto const axis_length = engine::length(axis);
    if (!(axis_length >= SMALLEST_CYLINDER_LENGTH)) {
        return;
    }
    auto const inverse_length = 1.0f / axis_length;
    auto const scaled_z = axis.z * inverse_length;
    auto const half_angle = angle * 0.5f;
    auto const sine = std::sin(half_angle);
    auto const cosine = std::cos(half_angle);
    engine::Quaternion<float> const rotation = {
        .x = axis.x * inverse_length * sine,
        .y = axis.y * inverse_length * sine,
        .z = sine * scaled_z,
        .w = cosine,
    };
    engine::Matrix4x3rm<float> rotation_matrix;
    rotation.to_matrix(rotation_matrix);
    frame.translate_locally(pivot.x, pivot.y, pivot.z);
    frame *= rotation_matrix;
    frame.translate_locally(-pivot.x, -pivot.y, -pivot.z);
}
}

void align_cylinder_frames(engine::Matrix4x3rm<float> const& fixed_frame, engine::Matrix4x3rm<float> const& inverse_rotation,
                           engine::Matrix4x3rm<float> const& moving_frame, engine::Matrix4x3rm<float> const& rotation,
                           engine::Vector3<float> const& fixed_pivot, engine::Vector3<float> const& moving_pivot, engine::Matrix4x3rm<float>& fixed_part_frame,
                           engine::Matrix4x3rm<float>& moving_part_frame) {
    auto const rest_direction = engine::normalized(moving_pivot - fixed_pivot);
    engine::Vector3<float> rotated_moving_pivot;
    engine::transform_point_matrix4x3rm_dispatched(rotation, moving_pivot, rotated_moving_pivot);
    auto const fixed_direction = engine::normalized(rotated_moving_pivot - fixed_pivot);
    auto const fixed_angle = static_cast<float>(engine::angle_between(rest_direction, fixed_direction, true));
    fixed_part_frame = fixed_frame;
    rotate_part_about_pivot(rest_direction, fixed_direction, fixed_angle, fixed_pivot, fixed_part_frame);
    engine::Vector3<float> moved_fixed_pivot;
    engine::transform_point_matrix4x3rm_dispatched(inverse_rotation, fixed_pivot, moved_fixed_pivot);
    auto const moving_direction = engine::normalized(moving_pivot - moved_fixed_pivot);
    auto const moving_angle = static_cast<float>(engine::angle_between(rest_direction, moving_direction, true));
    moving_part_frame = moving_frame;
    rotate_part_about_pivot(rest_direction, moving_direction, moving_angle, moving_pivot, moving_part_frame);
}

template <typename Base>
void VekomaFlyerCar<Base>::apply_pose() {
    engine::convert(this->frame, render_frame);
    auto const position = flyer_position;
    auto tilt_fade = 0.0f;
    auto part_fade = 0.0f;
    if (seat_parts_present[0] != 0 || seat_parts_present[1] != 0) {
        auto const remaining = 1.0f - position;
        tilt_fade = engine::Spline::fade_quintic_with_clamp((remaining + -0.3f) / 0.7f);
        part_fade = engine::Spline::fade_quintic_with_clamp(remaining / 0.3f);
    } else {
        auto const remaining = 1.0f - position;
        auto const square = remaining * remaining;
        auto const cube = remaining * square;
        auto const blend = remaining * (remaining * 6.0f + -15.0f) + 10.0f;
        tilt_fade = cube * blend;
    }
    auto const angle = tilt_fade * tilt_angle;
    auto rotation = engine::Matrix4x3rm<float>::identity();
    tilted_render_frame = render_frame;
    if (angle != 0) {
        rotation.rows[1][3] = tilt_pivot.x;
        rotation.rows[2][3] = tilt_pivot.y;
        rotation.rotate_locally_around_x(angle);
        rotation.translate_locally(0.0f, -tilt_pivot.x, -tilt_pivot.y);
        tilted_render_frame *= rotation;
    }
    if (cylinders_present[0] != 0 || cylinders_present[1] != 0 || cylinders_present[2] != 0) {
        auto inverse_rotation = rotation;
        inverse_rotation.invert_rigid();
        for (std::size_t index = 0; index < cylinders_present.size(); ++index) {
            if (cylinders_present[index] == 0) {
                continue;
            }
            align_cylinder_frames(render_frame, inverse_rotation, tilted_render_frame, rotation, cylinder_pivots[index].fixed_pivot,
                                  cylinder_pivots[index].moving_pivot, cylinder_frames[index].fixed_part_frame,
                                  cylinder_frames[index].moving_part_frame);
        }
    }
    for (std::size_t index = 0; index < seat_parts_present.size(); ++index) {
        if (seat_parts_present[index] == 0) {
            continue;
        }
        auto const& offset = seat_part_offsets[index];
        seat_part_frames[index] = tilted_render_frame;
        seat_part_frames[index].translate_locally(part_fade * offset.x, part_fade * offset.y, part_fade * offset.z);
    }
}

template <typename Base>
void BAndMFlyerCar<Base>::update(float) {
    auto const position = this->train->flyer_position;
    if (position == flyer_position) {
        return;
    }
    flyer_position = position;
    this->mark_changed(RollThingChange::pose);
}

template <typename Base>
bool BAndMFlyerCar<Base>::pose_linkage(engine::Matrix4x3rm<float> const& tilt) {
    engine::Vector3<float> const seat_pivot = {.x = 0, .y = -0.47f, .z = 0.229f};
    engine::Vector3<float> const link_pivot = {.x = 0, .y = -0.737f, .z = 0.229f};
    engine::Vector3<float> const frame_pivot = {.x = 0, .y = -0.814f, .z = -0.547f};
    auto seat_alpha = 0.0;
    auto seat_beta = 0.0;
    auto seat_gamma = 0.0;
    if (!engine::GraphTools::triangle_angles(0.7833632826805115, 0.2669999897480011, 0.7855756282806396, seat_alpha, seat_beta, seat_gamma)) {
        return false;
    }
    engine::Vector3<float> tilted_seat_pivot;
    engine::transform_point_matrix4x3rm_dispatched(tilt, seat_pivot, tilted_seat_pivot);
    auto const reach = static_cast<double>(engine::length(tilted_seat_pivot - frame_pivot));
    auto reach_alpha = 0.0;
    auto reach_beta = 0.0;
    auto reach_gamma = 0.0;
    if (!engine::GraphTools::triangle_angles(reach, 0.2669999897480011, 0.779810905456543, reach_alpha, reach_beta, reach_gamma)) {
        return false;
    }
    auto closing_alpha = 0.0;
    auto closing_beta = 0.0;
    auto closing_gamma = 0.0;
    if (!engine::GraphTools::triangle_angles(0.7833632826805115, reach, 0.21702075004577637, closing_alpha, closing_beta, closing_gamma)) {
        return false;
    }
    auto upper_link = engine::Matrix4x3rm<float>::identity();
    upper_link.rows[0][3] = seat_pivot.x;
    upper_link.rows[1][3] = seat_pivot.y;
    upper_link.rows[2][3] = seat_pivot.z;
    upper_link.rotate_locally_around_x(static_cast<float>(seat_gamma - reach_gamma - closing_gamma));
    upper_link.translate_locally(-seat_pivot.x, -seat_pivot.y, -seat_pivot.z);
    auto linked = tilt;
    linked *= upper_link;
    upper_link_frame = tilted_render_frame;
    upper_link_frame *= upper_link;
    engine::Vector3<float> linked_link_pivot;
    engine::transform_point_matrix4x3rm_dispatched(linked, link_pivot, linked_link_pivot);
    auto const base_distance = engine::length(linked_link_pivot - frame_pivot);
    auto const link_distance = engine::length(linked_link_pivot - link_pivot);
    auto lower_alpha = 0.0;
    auto lower_beta = 0.0;
    auto lower_gamma = 0.0;
    if (!engine::GraphTools::triangle_angles(0.779810905456543, static_cast<double>(base_distance), static_cast<double>(link_distance), lower_alpha,
                                           lower_beta, lower_gamma)) {
        return false;
    }
    auto lower_link = engine::Matrix4x3rm<float>::identity();
    lower_link.rows[1][3] = -0.814f;
    lower_link.rows[2][3] = -0.547f;
    lower_link.rotate_locally_around_x(static_cast<float>(lower_gamma));
    lower_link.translate_locally(-0.0f, 0.814f, 0.547f);
    lower_link_frame = render_frame;
    lower_link_frame *= lower_link;
    engine::Vector3<float> const cylinder_fixed_pivot = {.x = 0, .y = -0.381f, .z = -0.507f};
    engine::Vector3<float> const cylinder_moving_pivot = {.x = 0, .y = -0.381f, .z = 0.236f};
    auto inverse_tilt = tilt;
    inverse_tilt.invert_rigid();
    align_cylinder_frames(tilted_render_frame, tilt, render_frame, inverse_tilt, cylinder_fixed_pivot, cylinder_moving_pivot,
                          cylinder_frames.fixed_part_frame, cylinder_frames.moving_part_frame);
    return true;
}

template <typename Base>
void BAndMFlyerCar<Base>::apply_pose() {
    engine::convert(this->frame, render_frame);
    auto const position = flyer_position;
    auto part_fade = 1.0f;
    auto angle = 0.0f;
    if (position == 1.0f) {
        part_fade = 0.0f;
    } else if (position == 0.0f) {
        angle = 1.4835298f;
    } else {
        auto lift = 0.0f;
        if (this->train->flyer_motion == FlyerMotion::tilting) {
            auto const cubic = engine::Spline::fade_cubic_with_clamp(position / -0.5019113f + 1.0f);
            lift = std::asin((cubic * 0.382f + -0.74f + 0.6f) / 0.30325073f);
            part_fade = engine::Spline::fade_quintic_with_clamp((position + -0.5173173f) / -0.20467967f + 1.0f);
        } else {
            auto const remaining = 1.0f - position;
            part_fade = engine::Spline::fade_quintic_with_clamp((remaining + -0.278003f) / 0.20467967f);
            auto const cubic = engine::Spline::fade_cubic_with_clamp((remaining + -0.49808872f) / 0.5019113f);
            lift = std::asin((cubic * 0.382f + -0.74f + 0.6f) / 0.30325073f);
        }
        angle = (lift + 0.47987032f) / 1.403872f * 1.4835298f;
    }
    if (angle == 0.0f) {
        tilted_render_frame = render_frame;
        upper_link_frame = render_frame;
        lower_link_frame = render_frame;
        cylinder_frames.moving_part_frame = render_frame;
        cylinder_frames.fixed_part_frame = render_frame;
    } else {
        auto tilt = engine::Matrix4x3rm<float>::identity();
        tilt.rows[1][3] = -0.597f;
        tilt.rows[2][3] = -0.544f;
        tilt.rotate_locally_around_x(angle);
        tilt.translate_locally(-0.0f, 0.597f, 0.544f);
        tilted_render_frame = render_frame;
        tilted_render_frame *= tilt;
        if (!pose_linkage(tilt)) {
            upper_link_frame = render_frame;
            lower_link_frame = render_frame;
            cylinder_frames.moving_part_frame = render_frame;
            cylinder_frames.fixed_part_frame = render_frame;
        }
    }
    seat_part_frames[0] = render_frame;
    if (part_fade == 0.0f) {
        seat_part_frames[1] = render_frame;
        return;
    }
    seat_part_frames[0].translate_locally(part_fade * 0.15f, 0, 0);
    seat_part_frames[1] = render_frame;
    seat_part_frames[1].translate_locally(part_fade * -0.15f, 0, 0);
}

template <typename Base>
void Arrow4DCar<Base>::update_object_frames() {
    std::array<NamedFrameBinding, 7> bindings = {{
        {.name = "XSEAT", .frame = &seat_frame},
        {.name = "XGEARBAR", .frame = &chassis_frame},
        {.name = "XGEARPVTL", .frame = &wheel_frames[0]},
        {.name = "XGEARPVTR", .frame = &wheel_frames[1]},
        {.name = "XGEARPCHL", .frame = &arm_frames[0]},
        {.name = "XGEARPCHR", .frame = &arm_frames[1]},
        {.name = nullptr, .frame = &render_frame},
    }};
    this->apply_named_frames(7, bindings.data());
}

template <typename Base>
void VekomaMK1102Car<Base>::update_object_frames() {
    std::array<NamedFrameBinding, 2> bindings = {{
        {.name = "XSEAT", .frame = &rotated_render_frame},
        {.name = nullptr, .frame = &render_frame},
    }};
    this->apply_named_frames(2, bindings.data());
}

template <typename Base>
void SwingingCar<Base>::update_object_frames() {
    std::array<NamedFrameBinding, 6> bindings = {{
        {.name = "SWINGCAR", .frame = &swung_render_frame},
        {.name = "SWINGRODL", .frame = &upper_link_frames[0]},
        {.name = "SWINGRODR", .frame = &upper_link_frames[1]},
        {.name = "SWINGCYLL", .frame = &lower_link_frames[0]},
        {.name = "SWINGCYLR", .frame = &lower_link_frames[1]},
        {.name = nullptr, .frame = &render_frame},
    }};
    this->apply_named_frames(6, bindings.data());
}

template <typename Base>
void SwingingCar<Base>::update_animations() {
    this->update_harness_animation();
    this->animate_wheels();
    this->update_rendered_objects();
    swing_model.reset();
    this->mark_changed(RollThingChange::pose);
}

template <typename Base>
void VekomaFlyerCar<Base>::update_object_frames() {
    std::array<NamedFrameBinding, 10> bindings;
    std::size_t next = 0;
    bindings[next++] = {.name = "FLYCAR", .frame = &tilted_render_frame};
    if (cylinders_present[0] != 0) {
        bindings[next++] = {.name = "FLYCYLA", .frame = &cylinder_frames[0].moving_part_frame};
        bindings[next++] = {.name = "FLYRODA", .frame = &cylinder_frames[0].fixed_part_frame};
    }
    if (cylinders_present[1] != 0) {
        bindings[next++] = {.name = "FLYCYLB", .frame = &cylinder_frames[1].moving_part_frame};
        bindings[next++] = {.name = "FLYRODB", .frame = &cylinder_frames[1].fixed_part_frame};
    }
    if (cylinders_present[2] != 0) {
        bindings[next++] = {.name = "FLYCYLC", .frame = &cylinder_frames[2].moving_part_frame};
        bindings[next++] = {.name = "FLYRODC", .frame = &cylinder_frames[2].fixed_part_frame};
    }
    if (seat_parts_present[0] != 0) {
        bindings[next++] = {.name = "FLYBOLTA", .frame = &seat_part_frames[0]};
    }
    if (seat_parts_present[1] != 0) {
        bindings[next++] = {.name = "FLYBOLTB", .frame = &seat_part_frames[1]};
    }
    bindings[next++] = {.name = nullptr, .frame = &render_frame};
    this->apply_named_frames(static_cast<std::int32_t>(next), bindings.data());
}

template <typename Base>
void BAndMFlyerCar<Base>::update_object_frames() {
    std::array<NamedFrameBinding, 8> bindings = {{
        {.name = "FLYLFTR", .frame = &tilted_render_frame},
        {.name = "FLYCPLR", .frame = &upper_link_frame},
        {.name = "FLYCAR", .frame = &lower_link_frame},
        {.name = "FLYRODA", .frame = &cylinder_frames.fixed_part_frame},
        {.name = "FLYCYLA", .frame = &cylinder_frames.moving_part_frame},
        {.name = "FLYBOLTA", .frame = &seat_part_frames[0]},
        {.name = "FLYBOLTB", .frame = &seat_part_frames[1]},
        {.name = nullptr, .frame = &render_frame},
    }};
    this->apply_named_frames(8, bindings.data());
}

template <typename Car>
void FlyerCarParameters::copy_to(Car& car) const {
    car.tilt_pivot = {.x = static_cast<float>(origin[0]), .y = static_cast<float>(origin[1])};
    car.tilt_angle = static_cast<float>(engine::radians(tilt_angle_degrees));
    car.cylinders_present[0] = presence_flags[0];
    car.cylinders_present[1] = presence_flags[1];
    car.cylinders_present[2] = presence_flags[2];
    car.cylinder_pivots[0].moving_pivot = to_single_precision(pivot_offsets[0]);
    car.cylinder_pivots[0].fixed_pivot = to_single_precision(pivot_offsets[1]);
    car.cylinder_pivots[1].moving_pivot = to_single_precision(pivot_offsets[2]);
    car.cylinder_pivots[1].fixed_pivot = to_single_precision(pivot_offsets[3]);
    car.cylinder_pivots[2].moving_pivot = to_single_precision(pivot_offsets[4]);
    car.cylinder_pivots[2].fixed_pivot = to_single_precision(pivot_offsets[5]);
    car.seat_parts_present[0] = presence_flags[3];
    car.seat_parts_present[1] = presence_flags[4];
    car.seat_part_offsets[0] = to_single_precision(pivot_offsets[6]);
    car.seat_part_offsets[1] = to_single_precision(pivot_offsets[7]);
    car.flyer_position = 0;
}

template <typename Base>
VekomaFlyerCar<Base>::VekomaFlyerCar(std::int32_t index, FlyerCarParameters const* parameters)
    : Base(index) {
    render_frame = engine::Matrix4x3rm<float>::identity();
    tilted_render_frame = engine::Matrix4x3rm<float>::identity();
    for (auto& frames : cylinder_frames) {
        frames.moving_part_frame = engine::Matrix4x3rm<float>::identity();
        frames.fixed_part_frame = engine::Matrix4x3rm<float>::identity();
    }
    for (auto& frame : seat_part_frames) {
        frame = engine::Matrix4x3rm<float>::identity();
    }
    parameters->copy_to(*this);
}

template <typename Base>
BAndMFlyerCar<Base>::BAndMFlyerCar(std::int32_t index, FlyerCarParameters const* parameters)
    : Base(index) {
    render_frame = engine::Matrix4x3rm<float>::identity();
    tilted_render_frame = engine::Matrix4x3rm<float>::identity();
    upper_link_frame = engine::Matrix4x3rm<float>::identity();
    lower_link_frame = engine::Matrix4x3rm<float>::identity();
    cylinder_frames.moving_part_frame = engine::Matrix4x3rm<float>::identity();
    cylinder_frames.fixed_part_frame = engine::Matrix4x3rm<float>::identity();
    parameters->copy_to(*this);
}

template <typename Base>
SwingingCar<Base>::SwingingCar(std::int32_t index, std::array<double, 6> const* parameters)
    : Base(index) {
    upper_pivot = {.x = static_cast<float>((*parameters)[2]), .y = static_cast<float>((*parameters)[3])};
    lower_pivot = {.x = static_cast<float>((*parameters)[4]), .y = static_cast<float>((*parameters)[5])};
    swing_model.pivot_offset = (*parameters)[0];
    swing_model.arm_length = (*parameters)[1];
    swing_model.reset();
    render_frame = engine::Matrix4x3rm<float>::identity();
    swung_render_frame = engine::Matrix4x3rm<float>::identity();
    lower_link_frames[0] = engine::Matrix4x3rm<float>::identity();
    lower_link_frames[1] = engine::Matrix4x3rm<float>::identity();
    upper_link_frames[0] = engine::Matrix4x3rm<float>::identity();
    upper_link_frames[1] = engine::Matrix4x3rm<float>::identity();
}

template <typename Base>
Arrow4DCar<Base>::Arrow4DCar(std::int32_t index)
    : Base(index) {
    speed_average.index = 0;
    speed_average.count = 0;
    speed_average.inverse_count = 0;
    render_frame = engine::Matrix4x3rm<float>::identity();
    seat_frame = engine::Matrix4x3rm<float>::identity();
    chassis_frame = engine::Matrix4x3rm<float>::identity();
    wheel_frames[0] = engine::Matrix4x3rm<float>::identity();
    wheel_frames[1] = engine::Matrix4x3rm<float>::identity();
    arm_frames[0] = engine::Matrix4x3rm<float>::identity();
    arm_frames[1] = engine::Matrix4x3rm<float>::identity();
}

template <typename Base>
VekomaMK1102Car<Base>::VekomaMK1102Car(std::int32_t index)
    : Base(index) {
    render_frame = engine::Matrix4x3rm<float>::identity();
    rotated_render_frame = engine::Matrix4x3rm<float>::identity();
}

template struct Arrow4DCar<BackBalancedCar>;
template struct Arrow4DCar<FrontBalancedCar>;
template struct VekomaMK1102Car<BackBalancedCar>;
template struct VekomaMK1102Car<FrontBalancedCar>;
template struct SwingingCar<BackBalancedCar>;
template struct SwingingCar<FrontBalancedCar>;
template struct VekomaFlyerCar<BackBalancedCar>;
template struct BAndMFlyerCar<BackBalancedCar>;
template struct BAndMFlyerCar<FrontBalancedCar>;

Car::Car(std::int32_t index)
    : RollThing(index) {
    frame = engine::Matrix4x3rm<double>::identity();
}
}
