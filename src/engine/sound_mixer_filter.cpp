#include "engine/sound_mixer_filter.hpp"

namespace engine {
float SoundMixerFilter::filter_sample(float input) {
    auto const product = input_history[0] * feed_forward[1];
    auto value = input * feed_forward[0] + product;
    value = input_history[1] * feed_forward[2] + value;
    value = -output_history[0] * feedback[0] + value;
    value = -output_history[1] * feedback[1] + value;
    auto const previous_input = input_history[0];
    auto const previous_output = output_history[0];
    input_history = {input, previous_input};
    output_history = {value, previous_output};
    return value;
}
}
