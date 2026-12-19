#include "nolimits/transport_device.hpp"

#include "nolimits/brake_device.hpp"
#include "nolimits/bwd_off_fwd_switchable_device.hpp"
#include "nolimits/device.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/play_session.hpp"
#include "nolimits/rotating_wheels.hpp"
#include "nolimits/units.hpp"

#include <cmath>
#include <cstddef>
#include <initializer_list>

namespace nolimits {
namespace {
constexpr double WHEEL_ACCELERATION = units::acceleration(0.7);
}

void TransportDevice::update(float time_step) {
    auto target = 0.0;
    if (direction == DeviceDirection::backward) {
        target = -nominal_speed;
    } else if (direction == DeviceDirection::forward) {
        target = nominal_speed;
    }
    auto step = static_cast<double>(time_step);
    if (wheel_speed != target) {
        if (wheel_speed > target) {
            wheel_speed = step * -WHEEL_ACCELERATION + wheel_speed;
            if (wheel_speed < target) {
                wheel_speed = target;
            }
        } else {
            wheel_speed = step * WHEEL_ACCELERATION + wheel_speed;
            if (wheel_speed > target) {
                wheel_speed = target;
            }
        }
    }
    if (wheel_speed != 0) {
        wheel_travel = wheel_speed * step + wheel_travel;
    }
}

void TransportDevice::set_sound_positions(std::size_t count, engine::Vector3<float> const* positions) {
    for (auto const* reference : {&running_sound, &start_sound, &stop_sound}) {
        if (reference->sound != nullptr) {
            reference->sound->store_positions(0.0f, count, positions);
        }
    }
}

void TransportDevice::set_direction(DeviceDirection new_direction) {
    if (direction == new_direction) {
        return;
    }
    direction = new_direction;
    auto* running = running_sound.sound.get();
    if (new_direction != DeviceDirection::off) {
        if (running != nullptr) {
            running->play(2.8f);
        }
        stop_sound.stop_immediately();
        if (!Device::coasters_started()) {
            return;
        }
        start_sound.start_immediately();
        return;
    }
    if (running != nullptr) {
        running->stop(3.0f);
    }
    start_sound.stop_immediately();
    if (!Device::coasters_started()) {
        return;
    }
    stop_sound.start_immediately();
}

void TransportDevice::update_train_sound(double) const {}

bool TransportDevice::is_linear_motor() const {
    return TransportShape::lsm <= slot_kind && slot_kind <= TransportShape::lim_large;
}

double TransportDevice::directed_speed() const {
    if (direction == DeviceDirection::off) {
        return 0;
    }
    if (direction == DeviceDirection::forward) {
        return nominal_speed;
    }
    return -nominal_speed;
}

void TransportDevice::configure(double speed, double acceleration, double deceleration) {
    nominal_speed = std::fabs(speed);
    nominal_acceleration = std::fabs(acceleration);
    nominal_deceleration = std::fabs(deceleration);
}

double TransportDevice::speed() const {
    return wheel_speed;
}

void TransportDevice::set_creep(bool) {
}

bool TransportDevice::supports_creep() const {
    return false;
}

void TransportDevice::update_scene_objects() {
    auto travel = wheel_travel;
    if (travel == 0) {
        return;
    }
    wheel_travel = 0;
    rotating_wheels.rotate(static_cast<float>(travel));
}

void TransportDevice::release_sounds() {
    running_sound.reset();
    start_sound.reset();
    stop_sound.reset();
    rotating_wheels.clear();
}

TransportDevice::TransportDevice(DeviceSlot new_slot, TransportShape new_slot_kind)
    : BwdOffFwdSwitchableDevice(new_slot), slot_kind(new_slot_kind) {}

TransportDevice::~TransportDevice() {
    running_sound.reset();
    start_sound.reset();
    stop_sound.reset();
}

void TransportDevice::stop() {
    if (direction != DeviceDirection::off) {
        set_direction(DeviceDirection::off);
    }
}
}
