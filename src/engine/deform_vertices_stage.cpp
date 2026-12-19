#include "engine/shader_program.hpp"

namespace engine {
void DeformVerticesStage::reset() {
    type = DeformVerticesType::move;
    wave_function = WaveFunction::sine;
    parameters = {};
}
}
