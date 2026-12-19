#include "nolimits/station_platform_device.hpp"

#include "nolimits/device.hpp"

#include <vector>

namespace nolimits {
bool StationPlatformDevice::is_required() const {
    if (travel > 0) {
        return true;
    }
    return longest_animation_time(scene_objects) > 0;
}

void StationPlatformDevice::update(float time_step) {
    if (motion == DeviceMotion::idle) {
        return;
    }
    moved = true;
    auto step = static_cast<double>(time_step);
    if (motion == DeviceMotion::increasing) {
        position = rate * step + position;
        if (position >= 1.0) {
            position = 1.0;
            motion = DeviceMotion::idle;
        }
        return;
    }
    position = position - rate * step;
    if (position <= 0) {
        position = 0;
        motion = DeviceMotion::idle;
    }
}

void StationPlatformDevice::start_decreasing() {
    if (motion == DeviceMotion::decreasing) {
        return;
    }
    motion = DeviceMotion::decreasing;
    increasing_sound.stop_immediately();
    restart_sound(decreasing_sound);
}

void StationPlatformDevice::start_increasing() {
    if (motion == DeviceMotion::increasing) {
        return;
    }
    motion = DeviceMotion::increasing;
    decreasing_sound.stop_immediately();
    restart_sound(increasing_sound);
}

void StationPlatformDevice::release_sounds() {
    travel = 0;
    decreasing_sound.reset();
    increasing_sound.reset();
}

void StationPlatformDevice::update_scene_objects() {
    if (!moved) {
        return;
    }
    moved = false;
    if (scene_objects.empty()) {
        return;
    }
    apply_animation_time(scene_objects, (1.0 - position) * travel);
}

void StationPlatformDevice::set_position_to_end(bool at_end) {
    position = at_end ? 1.0 : 0.0;
    if (scene_objects.empty()) {
        return;
    }
    apply_animation_time(scene_objects, (1.0 - position) * travel);
}

StationPlatformDevice::~StationPlatformDevice() {
    decreasing_sound.reset();
    increasing_sound.reset();
}
}
