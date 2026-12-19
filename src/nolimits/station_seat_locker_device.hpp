#pragma once

#include "engine/file_path.hpp"
#include "nolimits/device.hpp"
#include "nolimits/sound_reference.hpp"

namespace nolimits {
struct StationSeatLockerDevice : Device {
    double duration = 0;
    double time = 0;
    engine::FilePath raised_seats_object;
    engine::FilePath lowered_seats_object;
    SoundReference decreasing_sound;
    SoundReference increasing_sound;
    DeviceMotion motion = DeviceMotion::idle;
    bool moved = false;

    ~StationSeatLockerDevice() override;

    void start(engine::JobState* job, DevicePositions const& positions, bool without_train);
    bool is_required() const;
    void update(float time_step) override;
    void start_decreasing();
    void start_increasing();
    void release_sounds() override;
    void reset_scene_object_time(bool at_start);
    void update_scene_objects() override;
};
}
