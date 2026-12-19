#include "nolimits/ptc_front_balanced_car.hpp"

#include "engine/spline.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/double_suspended_car.hpp"
#include "nolimits/front_balanced_car.hpp"
#include "nolimits/gear.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace nolimits {
namespace {
double relative_yaw(engine::Matrix4x3rm<double> const& bogie_frame, engine::Matrix4x3rm<double> const& frame) {
    auto relative = bogie_frame;
    relative.invert_rigid();
    relative *= frame;
    return std::atan2(relative.rows[1][0], relative.rows[1][1]);
}
}

void PTCFrontBalancedCar::place_trailing_bogie(engine::Matrix4x3rm<double>& bogie_frame, engine::Matrix4x3rm<double> const& car_frame, double distance,
                                                 engine::Matrix4x3rm<double> const& previous_bogie_frame) {
    bogie_frame = car_frame;
    bogie_frame.translate_locally(0, 0, distance);
    bogie_frame.rotate_locally_around_z(-relative_yaw(previous_bogie_frame, bogie_frame));
}

void PTCFrontBalancedCar::update_after_frames() {
    if (!on_track || !has_changed(RollThingChange::placement)) {
        return;
    }
    auto& front = *front_gear;
    std::array<engine::Matrix4x3rm<double>, 2> frames;
    frames[0] = frame;
    if (front.has_rear_bogie) {
        frames[1] = frame;
    }
    front.set_bogie_frames(frames);
    auto& rear = *rear_gear;
    auto const distance = static_cast<double>(static_cast<float>(front.train_offset - rear.train_offset));
    auto const rear_has_rear_bogie = rear.has_rear_bogie;
    place_trailing_bogie(frames[0], frame, distance, rear.bogie_frames[0]);
    if (rear_has_rear_bogie) {
        place_trailing_bogie(frames[1], frame, distance, rear.bogie_frames[1]);
    }
    rear.set_bogie_frames(frames);
}

PTCFrontBalancedCar::PTCFrontBalancedCar(std::int32_t index)
    : FrontBalancedCar(index) {
}
}
