#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mutex.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/rc_sound.hpp"
#include "nolimits/rc_sound_layer.hpp"

#include <memory>

namespace nolimits {
struct StreamedSoundWrapper : engine::RefObject {
    explicit StreamedSoundWrapper(std::shared_ptr<RCSound> const& source);

    engine::Mutex mutex;
    std::shared_ptr<RCSound> sound;
    float volume = 0;
    float gain = 0;

    void set_volume(float new_volume);
    double playback_position();
    void start_immediately();
    void play();
    void stop_immediately();
    void stop(float fade_time);
    void set_gain(float new_gain);
    void fade_gain(float new_gain, float fade_time);
};
}
