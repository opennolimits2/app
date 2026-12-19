#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/section.hpp"
#include "nolimits/station_layout.hpp"

namespace nolimits {
struct StationGateExtents {
    float half_width = 0;
    float thickness = 0;
    float rear_z = 0;
    float front_z = 0;
    float gate_x = 0;
    engine::Vector2<float> first_scale;
    engine::Vector2<float> second_scale;
    engine::IntrusivePointer<engine::RefObject> first_material;
    engine::IntrusivePointer<engine::RefObject> second_material;

    void compute(StationLayout const* layout);
};
}
