#pragma once

#include "engine/lightwave/lightwave_object.hpp"
#include "engine/vector.hpp"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace engine::lightwave {
struct DiscontinuousUVMap_LWO2 {
    std::string name;
    std::vector<DiscontinuousUVValue_LWO2> values;
    PolygonList_LWO2* polygons = nullptr;

    DiscontinuousUVValue_LWO2& add_value();
};
}
