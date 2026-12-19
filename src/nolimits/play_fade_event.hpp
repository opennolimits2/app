#pragma once

#include "nolimits/play_event.hpp"
#include "nolimits/play_view.hpp"

#include <cstdint>

namespace nolimits {
struct PlayFadeEvent : PlayEvent {
    PlayFadeEvent(bool fade_in) : fade_in(fade_in) {
    }

    float elapsed = 0;
    bool fade_in = false;

    bool update(float seconds) override;
};
}
