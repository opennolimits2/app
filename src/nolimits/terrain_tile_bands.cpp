#include "nolimits/terrain_tile_bands.hpp"

#include "engine/game_object.hpp"
#include "nolimits/terrain_fitted_plane.hpp"

#include <cmath>
#include <cstddef>

namespace nolimits {
void TerrainTileBands::clear() {
    values = {};
}

void TerrainTileBands::fill(engine::Vector3<float> const* corners, TerrainFittedPlane const& plane, float upper_offset, float lower_offset) {
    for (std::size_t index = 0; index < 4; ++index) {
        auto const& corner = corners[index];
        values[index] = corner.x;
        values[4 + index] = corner.y;
        auto upper_band = -plane.coefficient_x * corner.x - upper_offset;
        upper_band = upper_band - plane.coefficient_y * corner.y;
        values[8 + index] = upper_band;
        auto lower_band = -plane.coefficient_x * corner.x - lower_offset;
        lower_band = lower_band - plane.coefficient_y * corner.y;
        values[12 + index] = lower_band;
    }
}
}
