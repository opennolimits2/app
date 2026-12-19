#include "nolimits/switch_track_device.hpp"

namespace nolimits {
void SwitchTrackDevice::release_sounds() {
    running_sound.reset();
    start_sound.reset();
    stop_sound.reset();
}

void SwitchTrackDevice::start_motor() {
    if (moving) {
        return;
    }
    moving = true;
    stop_sound.stop_immediately();
    start_sound.start_immediately();
    if (running_sound.sound != nullptr) {
        running_sound.sound->play(2.8f);
    }
}

void SwitchTrackDevice::stop_motor() {
    if (!moving) {
        return;
    }
    moving = false;
    if (running_sound.sound != nullptr) {
        running_sound.sound->stop(1.3f);
    }
    start_sound.stop_immediately();
    stop_sound.start_immediately();
}

SwitchTrackDevice::~SwitchTrackDevice() {
    running_sound.reset();
    start_sound.reset();
    stop_sound.reset();
}
}
