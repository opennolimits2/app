#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/vector.hpp"

namespace nolimits {
struct TerrainFittedPlane {
    float coefficient_x = 0;
    float coefficient_y = 0;
    float coefficient_z = 0;
    float offset = 0;

    void begin_range(float& upper_offset, float& lower_offset, float& error) const;
    void extend_range(engine::Vector3<float> const& point, float& upper_offset, float& lower_offset, float& error) const;
};
}
