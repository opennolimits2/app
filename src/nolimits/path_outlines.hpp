#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/file_path.hpp"
#include "engine/game_object.hpp"
#include "nolimits/path_collision_quad.hpp"
#include "nolimits/path_outline_vertex.hpp"

#include <map>
#include <vector>

namespace nolimits {
struct PathOutlines {
    std::vector<PathOutlineVertex> outline;
    std::vector<engine::Vector3<float>> centre_line;
    std::vector<PathCollisionQuad> collision_quads;
    engine::Plane<float> start_plane;
    engine::Plane<float> end_plane;
    float cap_radius;

    void push_centre_point(double x, double height, double z);
};
}
