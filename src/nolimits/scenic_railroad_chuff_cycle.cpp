#include "nolimits/scenic_railroad_chuff_cycle.hpp"

#include "engine/pseudo_number_generator.hpp"
#include "nolimits/car.hpp"
#include "nolimits/rc_sound_loading.hpp"
#include "nolimits/scenic_railroad_loco_car.hpp"

namespace nolimits {
namespace {
constexpr double FIRST_DURATION_SPREAD = 0.1f;
}

void ScenicRailroadChuffCycle::begin() {
    phase = ChuffPhase::first;
    first_duration = static_cast<float>(engine::random_fraction() * FIRST_DURATION_SPREAD + 0.3f);
    second_duration = static_cast<float>(engine::random_fraction() * FIRST_DURATION_SPREAD + 0.44f);
    third_duration = static_cast<float>(engine::random_fraction() + 5.6f);
    elapsed = 0.0f;
    owner->restart_engine_sound();
}

void ScenicRailroadChuffCycle::advance(float time_step) {
    if (phase == ChuffPhase::third) {
        elapsed = elapsed + time_step;
        if (!(elapsed > third_duration + 0.44f)) {
            return;
        }
        if (auto* const sound = (&owner->first_engine_sound + owner->sound_toggle)->sound.get()) {
            sound->stop(3.0f);
        }
        phase = ChuffPhase::idle;
        return;
    }
    if (phase == ChuffPhase::second) {
        elapsed = elapsed + time_step;
        if (!(elapsed > second_duration)) {
            return;
        }
        owner->restart_engine_sound();
        phase = ChuffPhase::third;
        return;
    }
    if (phase != ChuffPhase::first) {
        return;
    }
    elapsed = elapsed + time_step;
    if (!(elapsed > first_duration)) {
        return;
    }
    if (auto* const sound = (&owner->first_engine_sound + owner->sound_toggle)->sound.get()) {
        sound->stop(0.3f);
    }
    phase = ChuffPhase::second;
}
}
