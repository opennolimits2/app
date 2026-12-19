#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/game_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/terrain_fitted_plane.hpp"

#include <array>

namespace nolimits {
struct TerrainTileBands {
    std::array<float, 16> values;

    void clear();
    void fill(engine::Vector3<float> const* corners, TerrainFittedPlane const& plane, float upper_offset, float lower_offset);
};
}
