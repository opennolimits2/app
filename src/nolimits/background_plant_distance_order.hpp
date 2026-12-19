#pragma once

#include "nolimits/background_plant_placement.hpp"

namespace nolimits {
struct BackgroundPlantDistanceOrder {
    bool operator()(BackgroundPlantPlacement const& left, BackgroundPlantPlacement const& right) const;
};
}
