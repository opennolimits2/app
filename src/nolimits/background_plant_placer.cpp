#include "nolimits/background_plant_placer.hpp"

#include "engine/read_write_lock.hpp"

namespace nolimits {
float BackgroundPlantPlacer::next_clamped_unit(engine::PseudoNumberGeneratorMT19937* state) {
    auto const draw = state->next_fraction();
    auto const scaled = draw * 2.0f - 1.0f;
    auto const limited = scaled < 1.0f ? scaled : 1.0f;
    return scaled > -1.0f ? limited : -1.0f;
}
}
