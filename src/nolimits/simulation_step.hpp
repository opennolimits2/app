#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {

struct SimulationStep {
    float real_time_step = 0;
    float time_step = 0;
    bool paused = false;
    bool running = false;

    bool advances() const {
        return !paused && running;
    }
};

}
