#include "engine/p_mesh_vertex.hpp"

#include "engine/prog_mesh_collapse.hpp"
#include "engine/prog_mesh_corner.hpp"

#include <cstdint>
#include <vector>

namespace engine {
void PMeshVertex::clear_cost_validity() const {
    auto const edge_count = signed_count(edges);
    if (edge_count < 1) {
        return;
    }
    for (std::uint32_t edge_index = 0; edge_index != static_cast<std::uint32_t>(edge_count); ++edge_index) {
        auto* const edge = edges[edge_index];
        edge->cost_valid = false;
        auto* const first_vertex = edge->vertices[0];
        auto* const second_vertex = edge->vertices[1];
        auto* neighbour = second_vertex == this ? first_vertex : nullptr;
        neighbour = first_vertex == this ? second_vertex : neighbour;
        auto const neighbour_count = signed_count(neighbour->edges);
        if (neighbour_count < 1) {
            continue;
        }
        for (std::uint32_t neighbour_position = 0; neighbour_position != static_cast<std::uint32_t>(neighbour_count); ++neighbour_position) {
            neighbour->edges[neighbour_position]->cost_valid = false;
        }
    }
}
}
