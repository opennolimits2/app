#pragma once

#include "engine/color.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/pseudo_number_generator_mt19937.hpp"
#include "engine/vector.hpp"
#include "nolimits/background_generator.hpp"
#include "nolimits/background_plant_layer.hpp"
#include "nolimits/background_plant_placement.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace nolimits {
struct BackgroundPlantPlacer {
    engine::PseudoNumberGeneratorMT19937* generator_state = nullptr;
    std::vector<BackgroundPlantPlacement>* placements = nullptr;
    BackgroundPlantLayer* layers = nullptr;
    float limit_radius = 0;
    float inner_radius = 0;
    BackgroundGenerator* generator = nullptr;
    float inverse_diameter = 0;
    std::int32_t layer_count = 0;
    std::array<float, 2> fade_distances = {};
    float billboard_distance_squared = 0;

    void place(std::int32_t const& first, std::int32_t const& last) const;

private:
    static float next_clamped_unit(engine::PseudoNumberGeneratorMT19937* state);
};
}
