#include "nolimits/rc_foot_step_sound.hpp"

#include "nolimits/foot_step_sound_loading.hpp"
#include "nolimits/main.hpp"
#include "nolimits/rc_sound.hpp"

#include <algorithm>
#include <functional>
#include <memory>

namespace nolimits {
RCFootStepSound::RCFootStepSound(std::shared_ptr<RCSound> const& source) : sound(source) {
    auto* const target = sound.get();
    if (!target->relative) {
        target->relative = true;
        target->mark_changed(SoundChange::relative);
    }
    if (target->environment_mode != EnvironmentMode::ambient) {
        target->environment_mode = EnvironmentMode::ambient;
        target->mark_changed(SoundChange::environment_mode);
    }
}

void RCFootStepSound::play(float new_volume) {
    auto* target = sound.get();
    auto current = target->volume;
    if (current != new_volume) {
        target->volume = new_volume;
        target->mark_changed(SoundChange::gain);
        current = new_volume;
    }
    target->state = SoundState::playing;
    target->restart = true;
    target->fade_rate = 0;
    target->gain = current;
    target->target_gain = current;
}
}
