#pragma once

#include "engine/game_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/device.hpp"
#include "nolimits/sound_reference.hpp"

namespace nolimits {
struct SwitchTrackDevice : Device {
    SoundReference running_sound;
    SoundReference start_sound;
    SoundReference stop_sound;
    bool moving = false;

    ~SwitchTrackDevice() override;

    void start_motor();
    void stop_motor();
    void release_sounds() override;
    void create_sounds(engine::JobState* job, engine::Vector3<float> const& position);
};
}
