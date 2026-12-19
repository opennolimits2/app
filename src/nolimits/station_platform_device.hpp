#pragma once

#include "engine/file_path.hpp"
#include "nolimits/device.hpp"
#include "nolimits/sound_reference.hpp"

namespace nolimits {
struct StationPlatformDevice : Device {
    double travel = 0;
    double rate = 0;
    double position = 0;
    engine::FilePath lower_platform_object;
    float lower_platform_offset = 0;
    engine::FilePath raise_platform_object;
    float raise_platform_offset = 0;
    SoundReference decreasing_sound;
    SoundReference increasing_sound;
    DeviceMotion motion = DeviceMotion::idle;
    bool moved = false;

    ~StationPlatformDevice() override;

    void start(engine::JobState* job, DevicePositions const& positions, bool has_train);
    bool is_required() const;
    void update(float time_step) override;
    void start_decreasing();
    void start_increasing();
    void release_sounds() override;
    void set_position_to_end(bool at_end);
    void update_scene_objects() override;
};
}
