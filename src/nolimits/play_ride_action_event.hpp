#pragma once

#include "nolimits/play.hpp"
#include "nolimits/play_event.hpp"

namespace nolimits {
struct PlayRideActionEvent : PlayEvent {
    PlayRideActionEvent(RideAction action) : action(action) {
    }

    RideAction action;

    bool update(float seconds) override;
};
}
