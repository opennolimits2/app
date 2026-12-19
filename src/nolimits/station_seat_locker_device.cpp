#include "nolimits/station_seat_locker_device.hpp"

#include "nolimits/device.hpp"

#include <vector>

namespace nolimits {
bool StationSeatLockerDevice::is_required() const {
    if (duration > 0) {
        return true;
    }
    return longest_animation_time(scene_objects) > 0;
}

void StationSeatLockerDevice::update(float time_step) {
    if (motion == DeviceMotion::idle) {
        return;
    }
    moved = true;
    auto step = static_cast<double>(time_step);
    if (motion == DeviceMotion::increasing) {
        time = time + step;
        if (time >= duration) {
            time = duration;
            motion = DeviceMotion::idle;
        }
        return;
    }
    time = time - step;
    if (time <= 0) {
        time = 0;
        motion = DeviceMotion::idle;
    }
}

void StationSeatLockerDevice::start_decreasing() {
    if (motion == DeviceMotion::decreasing) {
        return;
    }
    motion = DeviceMotion::decreasing;
    increasing_sound.stop_immediately();
    restart_sound(decreasing_sound);
}

void StationSeatLockerDevice::start_increasing() {
    if (motion == DeviceMotion::increasing) {
        return;
    }
    motion = DeviceMotion::increasing;
    decreasing_sound.stop_immediately();
    restart_sound(increasing_sound);
}

void StationSeatLockerDevice::release_sounds() {
    duration = 0;
    decreasing_sound.reset();
    increasing_sound.reset();
}

void StationSeatLockerDevice::update_scene_objects() {
    if (!moved) {
        return;
    }
    moved = false;
    if (scene_objects.empty()) {
        return;
    }
    apply_animation_time(scene_objects, time);
}

void StationSeatLockerDevice::reset_scene_object_time(bool at_start) {
    if (scene_objects.empty()) {
        time = 0;
        return;
    }
    auto const longest_time = longest_animation_time(scene_objects);
    time = at_start ? 0.0 : longest_time;
    apply_animation_time(scene_objects, time);
}

StationSeatLockerDevice::~StationSeatLockerDevice() {
    decreasing_sound.reset();
    increasing_sound.reset();
}
}
