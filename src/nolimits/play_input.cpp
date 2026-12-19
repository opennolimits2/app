#include "nolimits/play.hpp"

#include "nolimits/interaction_object.hpp"
#include "nolimits/main.hpp"
#include "nolimits/pointed_object.hpp"
#include "nolimits/user_interface.hpp"

#include <algorithm>
#include <atomic>
#include <cstdint>

namespace nolimits {

float& screen_fade_level() {
    static float level = 1;
    return level;
}

bool& screen_fade_enabled() {
    static bool enabled = true;
    return enabled;
}

engine::Vector3<float>& view_movement_input() {
    static engine::Vector3<float> input;
    return input;
}

void trigger_pointed_object_action() {
    auto* const interaction = static_cast<NLInteractionObject*>(PointedObject::instance().object.get());
    if (interaction == nullptr) {
        return;
    }
    auto const state = interaction->pointing_state;
    if (state != PointingState::pointed_enabled &&
        !(interaction->process_action_events_when_disabled && state == PointingState::pointed_disabled)) {
        return;
    }
    if (interaction->triggered) {
        return;
    }
    interaction->triggered = true;
    std::atomic_ref{pointed_trigger_count}.fetch_add(1, std::memory_order_acq_rel);
}
}
