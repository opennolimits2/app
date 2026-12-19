#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct WallPoint {
    engine::Vector3<float> position;
    bool has_post = false;
};

struct WallEdge {
    std::int32_t first = 0;
    std::int32_t second = 0;
};

struct WallGraph {
    std::vector<WallPoint> points;
    std::vector<WallEdge> edges;

    std::int32_t add_point(engine::Vector3<float> const& position, bool has_post);
    void add_edge(std::int32_t first, std::int32_t second);
    void subdivide_edges(float maximum_length);
    bool is_single_edge_end(std::int32_t index) const;
};

struct WallPieceIndices {
    std::array<std::int32_t, 6> indices;
};

}
