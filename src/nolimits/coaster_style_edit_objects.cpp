#include "nolimits/band_m_sitdown_coaster_style.hpp"

#include "nolimits/a_steering_gear.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_styles.hpp"
#include "nolimits/edit_object.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/simple_steering_gear.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
namespace {
constexpr float WHEEL_HALF_DEPTH = 0.3f;
constexpr float WHEEL_TOP = 0.3f;
constexpr float WHEEL_BOTTOM = -0.2f;
constexpr float BOX_HALF_DEPTH = 0.2f;
constexpr float MARKER_HEIGHT = 0.1f;
constexpr float MARKER_INSET = -0.1f;
constexpr float TRIANGLE_WHEEL_HALF_EXTENT = 0.2f;

using Corners = std::array<engine::Vector3<float>, 4>;
using Box = std::array<engine::Vector3<float>, 8>;
using Triangle = std::array<engine::Vector3<float>, 3>;

Triangle wheel_triangle(float x) {
    return {{
        {x, TRIANGLE_WHEEL_HALF_EXTENT, -TRIANGLE_WHEEL_HALF_EXTENT},
        {x, TRIANGLE_WHEEL_HALF_EXTENT, TRIANGLE_WHEEL_HALF_EXTENT},
        {x, -TRIANGLE_WHEEL_HALF_EXTENT, 0.0f},
    }};
}

Box centered_axle_box(float half_length) {
    return {{
        {half_length, MARKER_INSET, MARKER_INSET},
        {half_length, MARKER_INSET, MARKER_HEIGHT},
        {-half_length, MARKER_INSET, MARKER_HEIGHT},
        {-half_length, MARKER_INSET, MARKER_INSET},
        {half_length, MARKER_HEIGHT, MARKER_INSET},
        {half_length, MARKER_HEIGHT, MARKER_HEIGHT},
        {-half_length, MARKER_HEIGHT, MARKER_HEIGHT},
        {-half_length, MARKER_HEIGHT, MARKER_INSET},
    }};
}

Corners wheel_corners(float x) {
    return {{
        {x, WHEEL_TOP, -WHEEL_HALF_DEPTH},
        {x, WHEEL_TOP, WHEEL_HALF_DEPTH},
        {x, WHEEL_BOTTOM, WHEEL_HALF_DEPTH},
        {x, WHEEL_BOTTOM, -WHEEL_HALF_DEPTH},
    }};
}

Box axle_box(float near_x, float far_x, float upper, float lower) {
    return {{
        {near_x, upper, -BOX_HALF_DEPTH},
        {near_x, upper, BOX_HALF_DEPTH},
        {far_x, upper, BOX_HALF_DEPTH},
        {far_x, upper, -BOX_HALF_DEPTH},
        {near_x, lower, -BOX_HALF_DEPTH},
        {near_x, lower, BOX_HALF_DEPTH},
        {far_x, lower, BOX_HALF_DEPTH},
        {far_x, lower, -BOX_HALF_DEPTH},
    }};
}

constexpr Box DEFAULT_CAR_BOX = {{
    {1.1f, 0.3f, -1.0f},
    {1.1f, 0.3f, 0.15f},
    {-1.1f, 0.3f, 0.15f},
    {-1.1f, 0.3f, -1.0f},
    {1.1f, 0.8f, -1.0f},
    {1.1f, 1.4f, 0.15f},
    {-1.1f, 1.4f, 0.15f},
    {-1.1f, 0.8f, -1.0f},
}};

constexpr std::array<engine::Vector3<float>, 9> ZERO_CAR_OUTLINE = {{
    {1.1f, 0.3f, -0.2f},
    {1.1f, 0.3f, 0.2f},
    {-1.1f, 0.3f, 0.2f},
    {-1.1f, 0.3f, -0.2f},
    {1.1f, 0.85f, -0.2f},
    {1.1f, 0.9f, 0.2f},
    {-1.1f, 0.9f, 0.2f},
    {-1.1f, 0.85f, -0.2f},
    {0.0f, 0.6f, -0.9f},
}};
}

void CoasterStyle::add_standard_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t, std::uint64_t) const {
    auto const* const style_track = track_style.get();
    auto const half_width = static_cast<float>(style_track->core.track_width * 0.5);
    auto const positive = wheel_corners(half_width);
    auto const negative = wheel_corners(-half_width);
    auto const is_upright = !style_track->core.inverted;
    auto const lower = is_upright ? BOX_HALF_DEPTH : MARKER_INSET;
    auto const upper = is_upright ? MARKER_HEIGHT : -BOX_HALF_DEPTH;
    auto const* const simple_gear = dynamic_cast<SimpleSteeringGear const*>(gear);
    if (simple_gear != nullptr) {
        auto const inset = half_width + MARKER_INSET;
        auto const box = axle_box(inset, -inset, upper, lower);
        stack->append_matrix(simple_gear->axle_frame);
        stack->add_box_lines(box.data());
        stack->pop();
        stack->append_matrix(simple_gear->wheel_frames[1]);
        stack->add_corner_loop(positive);
        stack->pop();
        stack->append_matrix(simple_gear->wheel_frames[0]);
        stack->add_corner_loop(negative);
        stack->pop();
        return;
    }
    auto const* const steering_gear = gear->steering_gear();
    if (steering_gear == nullptr) {
        return;
    }
    auto const inner_box = axle_box(BOX_HALF_DEPTH - half_width, -BOX_HALF_DEPTH - half_width, upper, lower);
    auto const outer_box = axle_box(half_width + BOX_HALF_DEPTH, half_width + -BOX_HALF_DEPTH, upper, lower);
    float arm_x = 0.0f;
    float arm_z = 0.0f;
    if (steering_gear->has_steering_linkage) {
        arm_x = static_cast<float>(steering_gear->steering_arm_x);
        arm_z = static_cast<float>(steering_gear->steering_arm_z);
    }
    auto const negated_arm_x = -arm_x;
    stack->append_matrix(steering_gear->knuckle_frames[0]);
    stack->add_box_lines(inner_box.data());
    if (steering_gear->has_steering_linkage) {
        engine::Vector3<float> const first = {negated_arm_x, MARKER_HEIGHT, arm_z};
        engine::Vector3<float> const second = {negated_arm_x, MARKER_INSET, arm_z};
        stack->add_spatial_line(&first, &second);
    }
    stack->pop();
    stack->append_matrix(steering_gear->knuckle_frames[1]);
    stack->add_box_lines(outer_box.data());
    if (steering_gear->has_steering_linkage) {
        engine::Vector3<float> const first = {arm_x, MARKER_HEIGHT, arm_z};
        engine::Vector3<float> const second = {arm_x, MARKER_INSET, arm_z};
        stack->add_spatial_line(&first, &second);
    }
    stack->pop();
    stack->append_matrix(steering_gear->swing_frames[0]);
    stack->add_corner_loop(negative);
    stack->pop();
    stack->append_matrix(steering_gear->swing_frames[1]);
    stack->add_corner_loop(positive);
    stack->pop();
    if (!steering_gear->has_steering_linkage) {
        return;
    }
    stack->append_matrix(steering_gear->tie_rod_frame);
    engine::Vector3<float> const first = {negated_arm_x, 0.0f, arm_z};
    engine::Vector3<float> const second = {arm_x, 0.0f, arm_z};
    stack->add_spatial_line(&first, &second);
    stack->pop();
}

void CoasterStyle::add_triangle_wheel_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t, std::uint64_t) const {
    auto const* const style_track = track_style.get();
    auto const half_width = static_cast<float>(style_track->core.track_width * 0.5);
    auto const is_upright = !style_track->core.inverted;
    auto const upper = is_upright ? MARKER_HEIGHT : -BOX_HALF_DEPTH;
    auto const lower = is_upright ? BOX_HALF_DEPTH : MARKER_INSET;
    auto const* const simple_gear = dynamic_cast<SimpleSteeringGear const*>(gear);
    if (simple_gear != nullptr) {
        auto const box = centered_axle_box(half_width + MARKER_INSET);
        auto const positive = wheel_triangle(half_width);
        auto const negative = wheel_triangle(-half_width);
        stack->append_matrix(simple_gear->axle_frame);
        stack->add_box_lines(box.data());
        stack->pop();
        stack->append_matrix(simple_gear->wheel_frames[1]);
        stack->add_triangle_loop(positive);
        stack->pop();
        stack->append_matrix(simple_gear->wheel_frames[0]);
        stack->add_triangle_loop(negative);
        stack->pop();
        return;
    }
    if (gear->has_rear_bogie == 0) {
        auto const box = centered_axle_box(half_width + MARKER_INSET);
        auto const positive = wheel_triangle(half_width);
        auto const negative = wheel_triangle(-half_width);
        stack->append_converted_matrix(gear->frame);
        stack->add_box_lines(box.data());
        stack->add_triangle_loop(positive);
        stack->add_triangle_loop(negative);
        stack->pop();
        return;
    }
    auto const* const steering_gear = gear->steering_gear();
    if (steering_gear == nullptr) {
        return;
    }
    auto const inner_box = axle_box(BOX_HALF_DEPTH - half_width, -BOX_HALF_DEPTH - half_width, upper, lower);
    auto const outer_box = axle_box(half_width + BOX_HALF_DEPTH, half_width + -BOX_HALF_DEPTH, upper, lower);
    float arm_x = 0.0f;
    float arm_z = 0.0f;
    if (steering_gear->has_steering_linkage) {
        arm_x = static_cast<float>(steering_gear->steering_arm_x);
        arm_z = static_cast<float>(steering_gear->steering_arm_z);
    }
    auto const negated_arm_x = -arm_x;
    auto const positive = wheel_triangle(half_width);
    auto const negative = wheel_triangle(-half_width);
    stack->append_matrix(steering_gear->knuckle_frames[0]);
    stack->add_box_lines(inner_box.data());
    if (steering_gear->has_steering_linkage) {
        engine::Vector3<float> const first = {negated_arm_x, MARKER_HEIGHT, arm_z};
        engine::Vector3<float> const second = {negated_arm_x, MARKER_INSET, arm_z};
        stack->add_spatial_line(&first, &second);
    }
    stack->pop();
    stack->append_matrix(steering_gear->knuckle_frames[1]);
    stack->add_box_lines(outer_box.data());
    if (steering_gear->has_steering_linkage) {
        engine::Vector3<float> const first = {arm_x, MARKER_HEIGHT, arm_z};
        engine::Vector3<float> const second = {arm_x, MARKER_INSET, arm_z};
        stack->add_spatial_line(&first, &second);
    }
    stack->pop();
    stack->append_matrix(steering_gear->swing_frames[1]);
    stack->add_triangle_loop(positive);
    stack->pop();
    stack->append_matrix(steering_gear->swing_frames[0]);
    stack->add_triangle_loop(negative);
    stack->pop();
    if (!steering_gear->has_steering_linkage) {
        return;
    }
    stack->append_matrix(steering_gear->tie_rod_frame);
    engine::Vector3<float> const first = {negated_arm_x, 0.0f, arm_z};
    engine::Vector3<float> const second = {arm_x, 0.0f, arm_z};
    stack->add_spatial_line(&first, &second);
    stack->pop();
}

void add_band_m_sitdown_zero_car_edit_objects(EditObjectMatrixStack* stack) {
    stack->add_zero_car_outline(ZERO_CAR_OUTLINE);
}

void BandMSitdownCoasterStyle::add_car_edit_objects(EditObjectMatrixStack* stack, Car const*, std::uint64_t car_index, std::uint64_t) const {
    if (static_cast<std::uint32_t>(car_index) == 0 && train_shape.has_zero_car) {
        add_band_m_sitdown_zero_car_edit_objects(stack);
        return;
    }
    stack->add_box_lines(DEFAULT_CAR_BOX.data());
}
}
