#include "engine/p_mesh_edge.hpp"

#include "engine/prog_mesh_collapse.hpp"

namespace engine {
bool PMeshEdge::touches_collapsed_vertex(PMeshVertex const* from, PMeshVertex const* to) const {
    auto const* const first_vertex = vertices[0];
    auto const* const second_vertex = vertices[1];
    if (first_vertex == from) {
        return second_vertex != to;
    }
    return second_vertex == from && first_vertex != to;
}

bool PMeshEdge::spans_collapsed_edge(PMeshVertex const* from, PMeshVertex const* to) const {
    auto const* const first_vertex = vertices[0];
    auto const* const second_vertex = vertices[1];
    return (first_vertex != to || second_vertex == from) && (second_vertex != to || first_vertex == from);
}
}
