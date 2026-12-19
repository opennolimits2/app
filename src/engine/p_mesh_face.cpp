#include "engine/p_mesh_face.hpp"

#include "engine/prog_mesh_collapse.hpp"

namespace engine {
void PMeshFace::remove_edge_slot(PMeshEdge const* edge) {
    auto* tail = edges[2];
    if (tail == edge) {
        tail = nullptr;
        edges[2] = nullptr;
    }
    if (edges[1] == edge) {
        edges[1] = tail;
        edges[2] = nullptr;
    }
    if (edges[0] == edge) {
        edges[0] = edges[1];
        edges[1] = edges[2];
        edges[2] = nullptr;
    }
}

void PMeshFace::insert_edge_slot(PMeshEdge* edge) {
    if (edges[0] == edge) {
        return;
    }
    if (edges[0] == nullptr) {
        edges[0] = edge;
        return;
    }
    if (edges[1] == edge) {
        return;
    }
    if (edges[1] == nullptr) {
        edges[1] = edge;
        return;
    }
    if (edges[2] != nullptr) {
        return;
    }
    edges[2] = edge;
}
}
