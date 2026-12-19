#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/switch_sounds.hpp"
#include "nolimits/track_trigger.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {
struct SwitchSoundSlot {
    std::unique_ptr<SwitchSounds> sounds;
    engine::IntrusivePointer<NLTrackTrigger> trigger;

    void play_passing_sound(std::int32_t bogie_index) const;
};
}
