#pragma once

#include "engine/oriented_bounding_box.hpp"
#include "engine/triangle_sweep.hpp"

#include <array>

namespace engine {
struct CollisionBox {
    OrientedBoundingBox box;
    std::array<Triangle, 12> triangles;

    void update_triangles();
};
}
