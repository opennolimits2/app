#pragma once

#include "nolimits/car.hpp"

namespace nolimits {
struct ScenicRailroadLocoCar;

struct ScenicRailroadChuffCycle {
    ScenicRailroadLocoCar* owner;
    float elapsed;
    float first_duration;
    float second_duration;
    float third_duration;
    ChuffPhase phase;

    void begin();
    void advance(float time_step);
};
}
