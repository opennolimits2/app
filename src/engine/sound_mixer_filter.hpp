#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/mutex.hpp"

#include <array>
#include <cstdint>

namespace engine {
struct SoundMixerFilter {
    std::array<float, 3> feed_forward;
    std::array<float, 2> feedback;
    std::array<float, 2> input_history;
    std::array<float, 2> output_history;
    bool enabled;

    float filter_sample(float input);
};
}
