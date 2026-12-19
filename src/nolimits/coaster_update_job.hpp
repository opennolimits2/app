#pragma once

#include "nolimits/play.hpp"
#include "nolimits/play_view.hpp"

#include <cstdint>

namespace nolimits {
struct Play;

struct CoasterUpdateJob {
    float time_step = 0;
    Play* play = nullptr;

    void run(std::int32_t const& index) const;
};
}
