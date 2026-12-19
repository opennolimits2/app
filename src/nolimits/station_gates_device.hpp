#pragma once

#include "nolimits/device.hpp"
#include "nolimits/sound_reference.hpp"

namespace nolimits {
struct StationGatesDevice : Device {
    double operating_time = 2;
    double rate = 0.5;
    double position = 0;
    double travel = 0;
    SoundReference sound;
    bool opening = false;
    bool closing = false;
    bool moved = false;
    bool plays_sound = false;

    explicit StationGatesDevice(bool new_plays_sound) : plays_sound(new_plays_sound) {}
    ~StationGatesDevice() override;

    void start(engine::JobState* job, DevicePositions const& positions, bool closed);
    void update(float time_step) override;
    void open();
    void close();
    void update_scene_objects() override;
    void release_sounds() override;
};
}
