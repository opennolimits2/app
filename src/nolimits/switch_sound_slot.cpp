#include "nolimits/switch_sound_slot.hpp"

#include "engine/intrusive_pointer.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "nolimits/park.hpp"
#include "nolimits/switch_sounds.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_trigger.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace nolimits {
namespace {
constexpr float MINIMUM_SWITCH_PITCH = 0.1f;
}

void SwitchSoundSlot::play_passing_sound(std::int32_t bogie_index) const {
    auto* const slot_sounds = sounds.get();
    if (slot_sounds == nullptr) {
        return;
    }
    auto const parity = bogie_index & 1;
    auto const index = static_cast<std::int64_t>(bogie_index < 0 ? -parity : parity);
    auto* const sound = (slot_sounds->references.data() + index)->sound.get();
    if (sound == nullptr) {
        return;
    }
    auto const randomized = engine::random_fraction() * 2.0 - 1.0;
    auto const scaled = static_cast<float>(randomized * 0.3f + 1.0);
    auto const limited = std::fmin(scaled, 10.0f);
    auto const pitch = scaled > MINIMUM_SWITCH_PITCH ? limited : MINIMUM_SWITCH_PITCH;
    sound->set_pitch(pitch);
    sound->state = SoundState::playing;
    sound->restart = true;
    sound->fade_rate = 0;
    sound->gain = sound->volume;
    sound->target_gain = sound->volume;
}
}
