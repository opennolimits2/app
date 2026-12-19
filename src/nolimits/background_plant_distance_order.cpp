#include "nolimits/background_plant_distance_order.hpp"

#include "nolimits/background_plant_placement.hpp"

namespace nolimits {
bool BackgroundPlantDistanceOrder::operator()(BackgroundPlantPlacement const& left, BackgroundPlantPlacement const& right) const {
    auto const left_squared = left.position.x * left.position.x + left.position.y * left.position.y + left.position.z * left.position.z;
    auto const right_squared = right.position.x * right.position.x + right.position.y * right.position.y + right.position.z * right.position.z;
    return left_squared < right_squared;
}
}
