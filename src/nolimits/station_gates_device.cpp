#include "nolimits/station_gates_device.hpp"

#include "nolimits/device.hpp"

#include <vector>

namespace nolimits {
void StationGatesDevice::update(float time_step) {
    if (opening) {
        position = rate * static_cast<double>(time_step) + position;
        if (position >= 1.0) {
            position = 1.0;
            opening = false;
        }
        moved = true;
        return;
    }
    if (!closing) {
        return;
    }
    position = position - rate * static_cast<double>(time_step);
    if (position <= 0) {
        position = 0;
        closing = false;
    }
    moved = true;
}

void StationGatesDevice::open() {
    closing = false;
    if (opening || position == 1.0) {
        return;
    }
    restart_sound(sound);
    opening = true;
}

void StationGatesDevice::close() {
    opening = false;
    if (closing) {
        return;
    }
    restart_sound(sound);
    closing = true;
}

void StationGatesDevice::release_sounds() {
    travel = 0;
    sound.reset();
}

void StationGatesDevice::update_scene_objects() {
    if (!moved) {
        return;
    }
    moved = false;
    if (scene_objects.empty()) {
        return;
    }
    apply_animation_time(scene_objects, position * travel);
}

StationGatesDevice::~StationGatesDevice() {
    sound.reset();
}
}
