#include "engine/lightwave/discontinuous_uv_map_lwo2.hpp"

#include "engine/lightwave/lightwave_object.hpp"

namespace engine::lightwave {
DiscontinuousUVValue_LWO2& DiscontinuousUVMap_LWO2::add_value() {
    return values.emplace_back();
}
}
