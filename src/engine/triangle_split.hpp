#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/standard_face.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>

namespace engine {

struct TriangleSplit {
    std::array<StandardFace, 3> faces;
    std::int32_t first_face_count = 0;
    std::int32_t second_face_count = 0;
    std::int32_t new_vertex_count = 0;
    std::array<std::array<float, 3>, 2> weights;

    void split_along_edge(std::uint32_t first, std::uint32_t second, std::uint32_t third, float first_distance, float second_distance, float third_distance);
    void split_triangle_by_plane(Vector3<float> const& first, Vector3<float> const& second, Vector3<float> const& third, Plane<float> const& plane);
};

}
