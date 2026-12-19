#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>

namespace engine {
struct PMeshEdge;
struct PMeshVertex;
struct ProgMeshSubObject;

struct PMeshFace {
    Vector3<float> normal;
    std::array<PMeshVertex*, 3> vertices = {};
    std::array<std::int32_t, 3> vertex_indices = {};
    std::array<std::uint16_t, 3> corner_values = {};
    std::array<PMeshEdge*, 3> edges = {};
    ProgMeshSubObject* owner = nullptr;
    std::int32_t sub_object_face = 0;

    std::int64_t corner_index(PMeshVertex const* vertex) const {
        if (vertices[2] == vertex) {
            return 2;
        }
        if (vertices[1] == vertex) {
            return 1;
        }
        return vertices[0] == vertex ? 0 : -1;
    }

    bool uses_edge(PMeshEdge const* edge) const {
        return edges[0] == edge || edges[1] == edge || edges[2] == edge;
    }

    void remove_edge_slot(PMeshEdge const* edge);
    void insert_edge_slot(PMeshEdge* edge);
};
}
