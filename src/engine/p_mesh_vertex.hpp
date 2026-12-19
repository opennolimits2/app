#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/p_mesh_face.hpp"
#include "engine/vector.hpp"

#include <cstdint>
#include <vector>

namespace engine {
struct PMeshEdge;
struct PMeshVertex;
struct PMeshFace;

struct PMeshVertex {
    PMeshVertex* next = nullptr;
    Vector3<float> position;
    std::vector<PMeshFace*> faces;
    std::vector<PMeshEdge*> edges;
    bool removed = false;

    void clear_cost_validity() const;
    void detach_edges();
};
}
