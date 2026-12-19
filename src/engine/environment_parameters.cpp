#include "engine/environment_parameters.hpp"

#include "engine/program_environment.hpp"
#include "engine/waveform.hpp"

#include <cstdint>
#include <span>

namespace engine {
float WaveformParameters::evaluate(float time) const {
    return evaluate_waveform(static_cast<std::int32_t>(function), base, amplitude, phase, frequency, time);
}
}
