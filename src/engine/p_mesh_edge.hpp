#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/p_mesh_face.hpp"
#include "engine/p_mesh_vertex.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace engine {
struct PMeshVertex;
struct PMeshFace;

struct PMeshEdge {
    std::array<PMeshVertex*, 2> vertices = {};
    std::vector<PMeshFace*> faces;
    std::int32_t index = 0;
    std::array<float, 2> side_costs = {};
    float cost = 0;
    bool collapse_to_first = false;
    bool cost_valid = false;
    std::array<std::uint8_t, 2> side_valid = {};
    bool deleted = false;
    bool active = false;

    bool touches_collapsed_vertex(PMeshVertex const* from, PMeshVertex const* to) const;
    bool spans_collapsed_edge(PMeshVertex const* from, PMeshVertex const* to) const;
};
}
