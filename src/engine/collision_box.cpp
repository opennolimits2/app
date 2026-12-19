#include "engine/collision_box.hpp"

#include <array>
#include <cstddef>

namespace engine {
void CollisionBox::update_triangles() {
    std::array<Vector3<float>, 8> corners;
    box.compute_corners(corners);
    constexpr std::array<std::array<std::size_t, 3>, 12> CORNER_INDICES = {{
        {0, 5, 4},
        {1, 5, 0},
        {3, 7, 5},
        {5, 1, 3},
        {4, 6, 2},
        {2, 0, 4},
        {7, 6, 4},
        {4, 5, 7},
        {0, 2, 3},
        {3, 1, 0},
        {3, 2, 6},
        {6, 7, 3},
    }};
    for (std::size_t triangle_index = 0; triangle_index < triangles.size(); ++triangle_index) {
        for (std::size_t vertex = 0; vertex < 3; ++vertex) {
            triangles[triangle_index].vertices[vertex] = corners[CORNER_INDICES[triangle_index][vertex]];
        }
    }
}
}
