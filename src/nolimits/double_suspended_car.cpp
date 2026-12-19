#include "nolimits/double_suspended_car.hpp"

#include "engine/spline.hpp"
#include "engine/vector.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/gear.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace nolimits {
bool DoubleSuspendedCar::begin_frame_update() {
    auto const& front = *front_gear;
    auto const& rear = *rear_gear;
    if (!front.on_track || !rear.on_track) {
        set_on_track(false);
        frame = engine::Matrix4x3rm<double>::identity();
        return false;
    }
    if (front.has_changed(RollThingChange::sky_light_changed) || rear.has_changed(RollThingChange::sky_light_changed)) {
        set_sky_light_factor((front.sky_light_factor + rear.sky_light_factor) * 0.5f);
    }
    if (on_track && !front.has_changed(RollThingChange::placement) &&
        !rear.has_changed(RollThingChange::placement)) {
        return false;
    }
    mark_changed(RollThingChange::placement);
    return true;
}

void DoubleSuspendedCar::suspend_from_balancing_gear(Gear const& gear, engine::Vector3<double> const& direction) {
    auto inverse_rotation = gear.frame;
    inverse_rotation.transpose_rotation();
    auto const local_direction = inverse_rotation.rotate_vector(direction);
    auto const height = gear.coupler_offset.y;
    auto const pitch = std::atan2(local_direction.y, -local_direction.z);
    auto const yaw = std::atan2(-local_direction.x, -local_direction.z);
    frame = gear.frame;
    frame.translate_locally(0, height, 0);
    frame.rotate_locally_around_y(yaw);
    frame.rotate_locally_around_x(pitch);
    frame.translate_locally(0, -height, 0);
    set_on_track(true);
}

DoubleSuspendedCar::DoubleSuspendedCar(std::int32_t index)
    : Car(index) {
}
}
