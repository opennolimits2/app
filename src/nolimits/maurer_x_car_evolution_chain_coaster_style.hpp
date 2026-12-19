#pragma once

#include "engine/file_path.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/maurer_x_car_evolution_coaster_style.hpp"

#include <cstdint>

namespace nolimits {
struct MaurerXCarEvolutionChainCoasterStyle : MaurerXCarEvolutionCoasterStyle {
    using MaurerXCarEvolutionCoasterStyle::MaurerXCarEvolutionCoasterStyle;

    engine::FilePath car_object_name(std::int32_t car_index, std::int32_t car_count) const override;
};
}
