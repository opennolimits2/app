#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/game_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/terrain_fitted_plane.hpp"

#include <array>

namespace nolimits {
struct TerrainPlaneFit {
    std::array<float, 9> sums;
    TerrainFittedPlane plane;

    void reset();
    void add_point(engine::Vector3<float> const& point);
    void solve();
};
}
