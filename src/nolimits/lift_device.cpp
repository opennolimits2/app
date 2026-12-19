#include "nolimits/lift_device.hpp"

#include "engine/file_path.hpp"
#include "nolimits/brake_device.hpp"
#include "nolimits/bwd_off_fwd_switchable_device.hpp"
#include "nolimits/device.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/main.hpp"

#include <cmath>
#include <memory>
#include <utility>

namespace nolimits {
void LiftDevice::set_direction(DeviceDirection new_direction) {
    direction = new_direction;
    drive->set_direction(new_direction);
}

void LiftDevice::configure(double speed, double acceleration, double deceleration) {
    nominal_speed = std::fabs(speed);
    nominal_acceleration = std::fabs(acceleration);
    nominal_deceleration = std::fabs(deceleration);
    drive->configure(speed, acceleration, deceleration);
    auto ratio = static_cast<float>(nominal_speed) / 28.8f;
    auto volume = ratio > 0 ? std::fmin(ratio, 1.0f) * 0.65f : 0.0f;
    if (primary_sound.sound != nullptr) {
        primary_sound.sound->set_volume(volume);
    }
    if (secondary_sound.sound != nullptr) {
        secondary_sound.sound->set_volume(volume);
    }
}

double LiftDevice::speed() const {
    return drive->speed();
}

void LiftDevice::set_creep(bool creep) {
    drive->set_creep(creep);
}

bool LiftDevice::supports_creep() const {
    return drive->supports_creep();
}

void LiftDevice::release_sounds() {
    primary_sound.reset();
    secondary_sound.reset();
    drive_speed = 0;
}

LiftDevice::LiftDevice(LiftMotorSoundType new_motor_sound_type, bool new_motor_at_end, std::shared_ptr<BwdOffFwdSwitchableDevice> new_drive)
    : BwdOffFwdSwitchableDevice(DeviceSlot::first), drive(std::move(new_drive)), motor_sound_type(new_motor_sound_type), motor_at_end(new_motor_at_end) {}

LiftDevice::~LiftDevice() {
    primary_sound.reset();
    secondary_sound.reset();
}

float LiftDevice::lift_sound_volume(double nominal_speed) {
    auto const ratio = static_cast<float>(nominal_speed) / 28.8f;
    if (ratio > 0) {
        return std::fmin(ratio, 1.0f) * 0.65f;
    }
    return 0.0f;
}

void LiftDevice::creep_forward() {
    if (!supports_creep()) {
        set_direction(DeviceDirection::off);
        return;
    }
    set_creep(true);
    set_direction(DeviceDirection::forward);
}
}
