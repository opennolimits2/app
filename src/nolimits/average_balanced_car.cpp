#include "nolimits/average_balanced_car.hpp"

#include "engine/graph_tools.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/quaternion.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/spline.hpp"
#include "engine/vector.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/double_suspended_car.hpp"
#include "nolimits/gear.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace nolimits {
Gear* AverageBalancedCar::balancing_gear() const {
    return front_gear.get();
}

void AverageBalancedCar::update_frame() {
    if (!begin_frame_update()) {
        return;
    }
    engine::GraphTools::slerp_frames(frame, front_gear->frame, rear_gear->frame, 0.5);
    set_on_track(true);
}

float AverageBalancedCar::elevation(engine::Vector3<double> const& direction) {
    return static_cast<float>(std::atan2(direction.y, std::sqrt(direction.z * direction.z + direction.x * direction.x)));
}

void AverageBalancedCar::tilt_around_axle(engine::Matrix4x3rm<float>& tilted_frame, float angle) {
    tilted_frame.translate_locally(0, 0.22f, 0);
    tilted_frame.rotate_locally_around_x(angle);
    tilted_frame.translate_locally(0, -0.22f, 0);
}

void AverageBalancedCar::apply_pose() {
    auto const& front = front_gear->frame;
    auto const& rear = rear_gear->frame;
    engine::Vector3<double> const left_wheel = {.x = -0.46, .y = 0.22, .z = 0};
    engine::Vector3<double> const right_wheel = {.x = 0.46, .y = 0.22, .z = 0};
    auto const left_direction = front.transform_point(left_wheel) - rear.transform_point(left_wheel);
    auto const right_direction = front.transform_point(right_wheel) - rear.transform_point(right_wheel);
    auto inverse_rotation = frame;
    inverse_rotation.transpose_rotation();
    auto const left_angle = elevation(inverse_rotation.rotate_vector(left_direction));
    auto const right_angle = elevation(inverse_rotation.rotate_vector(right_direction));
    engine::convert(frame, render_frame);
    side_frames[0] = render_frame;
    side_frames[1] = render_frame;
    tilt_around_axle(side_frames[0], left_angle);
    tilt_around_axle(side_frames[1], right_angle);
}

void AverageBalancedCar::update_object_frames() {
    std::array<NamedFrameBinding, 3> bindings = {{
        {.name = "AVGBALBARL", .frame = &side_frames[0]},
        {.name = "AVGBALBARR", .frame = &side_frames[1]},
        {.name = nullptr, .frame = &render_frame},
    }};
    apply_named_frames(3, bindings.data());
}

AverageBalancedCar::AverageBalancedCar(std::int32_t index)
    : DoubleSuspendedCar(index) {
    render_frame = engine::Matrix4x3rm<float>::identity();
    side_frames[0] = engine::Matrix4x3rm<float>::identity();
    side_frames[1] = engine::Matrix4x3rm<float>::identity();
}
}
