#pragma once

#include "engine/intrusive_pointer.hpp"

namespace engine {
struct MeshBase;

struct NodeOwner {
    NodeOwner();
    NodeOwner(NodeOwner const&) = delete;
    NodeOwner& operator=(NodeOwner const&) = delete;
    ~NodeOwner();

    IntrusivePointer<MeshBase> mesh;
    float minimum_distance = 0;
    float maximum_distance = 0;
    bool hidden = false;

    void set_mesh(MeshBase* replacement);
    void set_detail_range(float minimum, float maximum);
};
}
