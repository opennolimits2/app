#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/file_path.hpp"
#include "engine/game_object.hpp"
#include "nolimits/path_outline_vertex.hpp"

#include <array>
#include <cstdint>
#include <map>

namespace nolimits {
struct PathCollisionQuad {
    std::array<PathOutlineVertex, 4> vertices;
    float minimum_height;
    float maximum_height;
    std::int32_t vertex_count;

    PathCollisionQuad(PathOutlineVertex const& first, PathOutlineVertex const& second, PathOutlineVertex const& third,
                      PathOutlineVertex const& fourth);

    std::uint32_t build_clip_planes(engine::Plane<float>* planes, float margin) const;
};
}
